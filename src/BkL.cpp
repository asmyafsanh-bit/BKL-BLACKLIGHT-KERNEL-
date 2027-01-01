
#include "AEConfig.h"
#include "entry.h"
#include "AE_Effect.h"
#include "AE_EffectCB.h"
#include "AE_Macros.h"
#include "Param_Utils.h"

#include "bkl/glow.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <new>

namespace {

constexpr A_long kMajorVersion = 1;
constexpr A_long kMinorVersion = 0;
constexpr A_long kBugVersion = 0;
constexpr A_long kBuildVersion = 1;

enum ParamIndex {
    BKL_INPUT = 0,
    BKL_THRESHOLD,
    BKL_INTENSITY,
    BKL_RADIUS,
    BKL_SOFTNESS,
    BKL_PARAM_COUNT
};

enum ParamId {
    BKL_THRESHOLD_ID = 1,
    BKL_INTENSITY_ID,
    BKL_RADIUS_ID,
    BKL_SOFTNESS_ID
};

static PF_Err About(
    PF_InData* in_data,
    PF_OutData* out_data
)
{
    PF_SPRINTF(
        out_data->return_msg,
        "BLACKLIGHT KERNEL (BkL) 1.0.0\rNative Glow / Bloom effect"
    );

    return PF_Err_NONE;
}

static PF_Err GlobalSetup(PF_OutData* out_data)
{
    out_data->my_version = PF_VERSION(
        kMajorVersion,
        kMinorVersion,
        kBugVersion,
        PF_Stage_DEVELOP,
        kBuildVersion
    );

    out_data->out_flags = 0;
    out_data->out_flags2 = 0;

    return PF_Err_NONE;
}

static PF_Err ParamsSetup(
    PF_InData* in_data,
    PF_OutData* out_data
)
{
    PF_ParamDef def;
    AEFX_CLR_STRUCT(def);

    PF_ADD_FLOAT_SLIDERX(
        "Threshold",
        0.0, 1.0,
        0.0, 1.0,
        0.75, 2,
        PF_ValueDisplayFlag_PERCENT,
        0,
        BKL_THRESHOLD_ID
    );

    PF_ADD_FLOAT_SLIDERX(
        "Intensity",
        0.0, 5.0,
        0.0, 5.0,
        1.5, 2,
        PF_ValueDisplayFlag_NONE,
        0,
        BKL_INTENSITY_ID
    );

    PF_ADD_FLOAT_SLIDERX(
        "Radius",
        0.0, 100.0,
        0.0, 100.0,
        18.0, 1,
        PF_ValueDisplayFlag_NONE,
        0,
        BKL_RADIUS_ID
    );

    PF_ADD_FLOAT_SLIDERX(
        "Softness",
        0.0, 1.0,
        0.0, 1.0,
        0.85, 2,
        PF_ValueDisplayFlag_PERCENT,
        0,
        BKL_SOFTNESS_ID
    );

    out_data->num_params = BKL_PARAM_COUNT;

    return PF_Err_NONE;
}

static inline A_u_char ToByte(float value)
{
    const float scaled =
        std::max(0.0f, std::min(1.0f, value)) * 255.0f;

    return static_cast<A_u_char>(scaled + 0.5f);
}

static PF_Err Render(
    PF_ParamDef* params[],
    PF_LayerDef* output
)
{
    if (!params ||
        !params[BKL_INPUT] ||
        !output ||
        !output->data) {
        return PF_Err_BAD_CALLBACK_PARAM;
    }

    PF_LayerDef* input = &params[BKL_INPUT]->u.ld;

    if (!input->data ||
        input->width <= 0 ||
        input->height <= 0 ||
        output->width <= 0 ||
        output->height <= 0) {
        return PF_Err_BAD_CALLBACK_PARAM;
    }

    if (!params[BKL_THRESHOLD] ||
        !params[BKL_INTENSITY] ||
        !params[BKL_RADIUS] ||
        !params[BKL_SOFTNESS]) {
        return PF_Err_BAD_CALLBACK_PARAM;
    }

    const int width =
        std::min<int>(input->width, output->width);

    const int height =
        std::min<int>(input->height, output->height);

    try {
        bkl::Image source(width, height);

        for (int y = 0; y < height; ++y) {

            const auto* src_row =
                reinterpret_cast<const PF_Pixel8*>(
                    reinterpret_cast<const char*>(input->data)
                    + y * input->rowbytes
                );

            for (int x = 0; x < width; ++x) {

                const PF_Pixel8& px = src_row[x];

                bkl::Pixel& dst = source.at(x, y);

                dst.r = static_cast<float>(px.red) / 255.0f;
                dst.g = static_cast<float>(px.green) / 255.0f;
                dst.b = static_cast<float>(px.blue) / 255.0f;
                dst.a = static_cast<float>(px.alpha) / 255.0f;
            }
        }

        bkl::GlowSettings settings;

        settings.threshold =
            static_cast<float>(
                params[BKL_THRESHOLD]->u.fs_d.value
            );

        settings.intensity =
            static_cast<float>(
                params[BKL_INTENSITY]->u.fs_d.value
            );

        settings.radius =
            static_cast<float>(
                params[BKL_RADIUS]->u.fs_d.value
            );

        settings.softness =
            static_cast<float>(
                params[BKL_SOFTNESS]->u.fs_d.value
            );

        const bkl::Image result =
            bkl::GlowEngine::apply(source, settings);

        for (int y = 0; y < height; ++y) {

            auto* dst_row =
                reinterpret_cast<PF_Pixel8*>(
                    reinterpret_cast<char*>(output->data)
                    + y * output->rowbytes
                );

            for (int x = 0; x < width; ++x) {

                const bkl::Pixel& px = result.at(x, y);

                PF_Pixel8& dst = dst_row[x];

                dst.red = ToByte(px.r);
                dst.green = ToByte(px.g);
                dst.blue = ToByte(px.b);
                dst.alpha = ToByte(px.a);
            }
        }

        if (width != output->width ||
            height != output->height) {

            for (int y = 0; y < output->height; ++y) {

                auto* dst_row =
                    reinterpret_cast<PF_Pixel8*>(
                        reinterpret_cast<char*>(output->data)
                        + y * output->rowbytes
                    );

                for (int x = 0; x < output->width; ++x) {

                    if (x >= width || y >= height) {
                        dst_row[x] = PF_Pixel8{0, 0, 0, 0};
                    }
                }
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
)
{
    PF_Err result = PF_Err_INVALID_CALLBACK;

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
)
{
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
