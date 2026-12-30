#pragma once
namespace gpu {
// PassHash uses the source address. Keep a distinct, stable buffer for each variant.
inline const char* PresentationShader(bool colour, bool easu, bool sharpen) {
    if (!easu && !sharpen) return colour ? BlitColourHlsl() : kBlitHlsl;
    struct Sources {
        std::string source[8];
        Sources() {
            for (int i=2;i<8;i++) {
                auto& s=source[i];
                if (i&4) s="#define PON_SHARPEN 1\n";
                if (i&2) {
                    s+="#define AMD_EASU 1\n#define A_GPU 1\n#define A_HLSL 1\n#define FSR_EASU_F 1\n";
                    s+=
#include "ffx_a.inc"
                    ;
                    s+=
#include "ffx_fsr1.inc"
                    ;
                }
                s+=(i&1)?BlitColourHlsl():kBlitHlsl;
            }
        }
    };
    static const Sources shaders;
    return shaders.source[int(colour)+2*int(easu)+4*int(sharpen)].c_str();
}
} // namespace gpu
