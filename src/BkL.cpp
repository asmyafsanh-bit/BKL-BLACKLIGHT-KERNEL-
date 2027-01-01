#include "AEConfig.h"
#include "entry.h"
#include "AE_Effect.h"
#include "AE_EffectCB.h"
#include "AE_Macros.h"
#include "Param_Utils.h"
#include "bkl/glow.hpp"

#include <algorithm>
#include <new>

namespace {

static PF_Err About(
    PF_InData* in_data,
    PF_OutData* out_data
) {
    if (!in_data || !out_data)
        return PF_Err_BAD_CALLBACK_PARAM;

    PF_SPRINTF(
        out_data->return_msg,
        "BLACKLIGHT KERNEL (BkL) 1.0.0\rNative Glow / Bloom"
    );

    return PF_Err_NONE;
}

static PF_Err GlobalSetup(PF_OutData* out_data) {
    if (!out_data)
        return PF_Err_BAD_CALLBACK_PARAM;

    out_data->my_version = PF_VERSION(
        1, 0, 0, PF_Stage_DEVELOP, 1
    );

    out_data->out_flags = 0;
    out_data->out_flags2 = 0;

    return PF_Err_NONE;
}

enum {
    BKL_INPUT = 0,
    BKL_THRESHOLD,
    BKL_INTENSITY,
    BKL_RADIUS,
    BKL_SOFTNESS,
    BKL_NUM_PARAMS
};

static PF_Err ParamsSetup(
    PF_InData* in_data,
    PF_OutData* out_data
) {
    if (!in_data || !out_data)
        return PF_Err_BAD_CALLBACK_PARAM;

    PF_ParamDef def;
    AEFX_CLR_STRUCT(def);

    PF_ADD_FLOAT_SLIDERX(
        "Threshold", 0.0, 1.0,
        0.0, 1.0, 0.75, 2,
        PF_ValueDisplayFlag_PERCENT, 0, 1
    );

    PF_ADD_FLOAT_SLIDERX(
        "Intensity", 0.0, 5.0,
        0.0, 5.0, 1.5, 2,
        PF_ValueDisplayFlag_NONE, 0, 2
    );

    PF_ADD_FLOAT_SLIDERX(
        "Radius", 0.0, 100.0,
        0.0, 100.0, 18.0, 1,
        PF_ValueDisplayFlag_NONE, 0, 3
    );

    PF_ADD_FLOAT_SLIDERX(
        "Softness", 0.0, 1.0,
        0.0, 1.0, 0.85, 2,
        PF_ValueDisplayFlag_PERCENT, 0, 4
    );

    out_data->num_params = BKL_NUM_PARAMS;
    return PF_Err_NONE;
}

static inline A_u_char ToByte(float value) {
    value = std::clamp(value, 0.0f, 1.0f);
    return static_cast<A_u_char>(value * 255.0f + 0.5f);
}

static PF_Err Render(
    PF_ParamDef* params[],
    PF_LayerDef* output
) {
    if (!params || !output || !output->data)
        return PF_Err_BAD_CALLBACK_PARAM;

    PF_LayerDef* input = &params[BKL_INPUT]->u.ld;

    if (!input->data ||
        input->width <= 0 ||
        input->height <= 0)
        return PF_Err_BAD_CALLBACK_PARAM;

    const int width = std::min<int>(
        input->width, output->width
    );

    const int height = std::min<int>(
        input->height, output->height
    );

    if (width <= 0 || height <= 0)
        return PF_Err_BAD_CALLBACK_PARAM;

    try {
        bkl::Image source(width, height);

        for (int y = 0; y < height; ++y) {
            const auto* row =
                reinterpret_cast<const PF_Pixel8*>(
                    reinterpret_cast<const char*>(input->data)
                    + y * input->rowbytes
                );

            for (int x = 0; x < width; ++x) {
                const PF_Pixel8& px = row[x];
                bkl::Pixel& dst = source.at(x, y);

                dst.r = px.red / 255.0f;
                dst.g = px.green / 255.0f;
                dst.b = px.blue / 255.0f;
                dst.a = px.alpha / 255.0f;
            }
        }

        bkl::GlowSettings settings;

        settings.threshold = std::clamp(
            static_cast<float>(
                params[BKL_THRESHOLD]->u.fs_d.value
            ), 0.0f, 1.0f
        );

        settings.intensity = std::clamp(
            static_cast<float>(
                params[BKL_INTENSITY]->u.fs_d.value
            ), 0.0f, 5.0f
        );

        settings.radius = std::clamp(
            static_cast<float>(
                params[BKL_RADIUS]->u.fs_d.value
            ), 0.0f, 100.0f
        );

        settings.softness = std::clamp(
            static_cast<float>(
                params[BKL_SOFTNESS]->u.fs_d.value
            ), 0.0f, 1.0f
        );

        const bkl::Image result =
            bkl::GlowEngine::apply(source, settings);

        for (int y = 0; y < height; ++y) {
            auto* row =
                reinterpret_cast<PF_Pixel8*>(
                    reinterpret_cast<char*>(output->data)
                    + y * output->rowbytes
                );

            for (int x = 0; x < width; ++x) {
                const bkl::Pixel& px = result.at(x, y);
                PF_Pixel8& dst = row[x];

                dst.alpha = ToByte(px.a);
                dst.red = ToByte(px.r);
                dst.green = ToByte(px.g);
                dst.blue = ToByte(px.b);
            }
        }
    }
    catch (const std::bad_alloc&) {
        return PF_Err_OUT_OF_MEMORY;
    }
    catch (...) {
        return PF_Err_INTERNAL_STRUCT_DAMAGED;
    }

    return PF_Err_NONE;
}

} // namespace

extern "C" DllExport PF_Err PluginDataEntryFunction2(
    PF_PluginDataPtr inPtr,
    PF_PluginDataCB2 inPluginDataCallBackPtr,
    SPBasicSuite* inSPBasicSuitePtr,
    const char* inHostName,
    const char* inHostVersion
) {
    PF_Err result = PF_Err_NONE;

    result = PF_REGISTER_EFFECT_EXT2(
        inPtr,
        inPluginDataCallBackPtr,
        "Blacklight Kernel",
        "com.juvex.bkl.glow",
        "Juvex / Blacklight Kernel",
        AE_RESERVED_INFO,
        "EffectMain",
        "https://bkl.gt.tc"
    );

    return result;
}

extern "C" DllExport PF_Err EffectMain(
    PF_Cmd cmd,
    PF_InData* in_data,
    PF_OutData* out_data,
    PF_ParamDef* params[],
    PF_LayerDef* output,
    void* extra
) {
    (void)extra;

    switch (cmd) {
        case PF_Cmd_ABOUT:
            return About(in_data, out_data);

        case PF_Cmd_GLOBAL_SETUP:
            return GlobalSetup(out_data);

        case PF_Cmd_PARAMS_SETUP:
            return ParamsSetup(in_data, out_data);

        case PF_Cmd_RENDER:
            return Render(params, output);

        default:
            return PF_Err_NONE;
    }
}
