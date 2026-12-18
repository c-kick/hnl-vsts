// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// The files under concert/, taken into the plugin, and the MP3 decoder for them (minimp3, public domain).
//
// A compiler that knows #embed (GCC 15, Clang 19) takes the files in with that. An older one has the
// assembler do it (.incbin), which looks for the files from the folder the compiler is run in: this
// one, as the Makefile and tests/run.sh do. HNL_CONCERT_INCBIN asks for that way on any compiler.
#include <algorithm>

#include "dsp/Concert.hpp"

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wextra"
#endif
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_FLOAT_OUTPUT
#define MINIMP3_ONLY_MP3
#include "concert/minimp3.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#if defined(__has_embed) && !defined(HNL_CONCERT_INCBIN)

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wc23-extensions"
#endif

namespace {

const unsigned char k0[] = {
#embed "concert/keys-18.mp3"
};
const unsigned char k1[] = {
#embed "concert/keys-44.mp3"
};
const unsigned char k2[] = {
#embed "concert/keys-68.mp3"
};
const unsigned char k3[] = {
#embed "concert/keys-91.mp3"
};
const unsigned char k4[] = {
#embed "concert/keys-115.mp3"
};
const unsigned char k5[] = {
#embed "concert/hall.wav"
};

#define HNL_FILE(n) {k##n, sizeof(k##n)}

#else

#if defined(__APPLE__)
#define HNL_SECTION ".section __TEXT,__const"
#elif defined(_WIN32)
#define HNL_SECTION ".section .rdata,\"dr\""
#else
#define HNL_SECTION ".section .rodata"
#endif
#define HNL_STR2(x) #x
#define HNL_STR(x) HNL_STR2(x)
#define HNL_NAME(n) HNL_STR(__USER_LABEL_PREFIX__) "hnl_piano_concert_" #n
#define HNL_BIN(n, file) \
    __asm__(HNL_SECTION "\n" HNL_NAME(n) ":\n.incbin \"" file "\"\n" HNL_NAME(n) "_end:\n.byte 0\n.text\n"); \
    extern "C" const unsigned char hnl_piano_concert_##n[], hnl_piano_concert_##n##_end[];

HNL_BIN(0, "concert/keys-18.mp3")
HNL_BIN(1, "concert/keys-44.mp3")
HNL_BIN(2, "concert/keys-68.mp3")
HNL_BIN(3, "concert/keys-91.mp3")
HNL_BIN(4, "concert/keys-115.mp3")
HNL_BIN(5, "concert/hall.wav")

#define HNL_FILE(n) {hnl_piano_concert_##n, static_cast<size_t>(hnl_piano_concert_##n##_end - hnl_piano_concert_##n)}

namespace {

#endif

class Decoder : public hnl::concert::Mp3 {
public:
    explicit Decoder(const hnl::concert::Files::File& f) : at_(f.data), left_(f.size) { mp3dec_init(&dec_); }

    bool next(std::vector<float>& left, std::vector<float>& right) override {
        while (left_ > 0) {
            mp3dec_frame_info_t info;
            const int n = mp3dec_decode_frame(&dec_, at_, static_cast<int>(std::min<size_t>(left_, 1 << 20)), pcm_, &info);
            if (info.frame_bytes <= 0) break;
            at_ += info.frame_bytes;
            left_ -= std::min(left_, static_cast<size_t>(info.frame_bytes));
            if (n <= 0) continue;
            if (info.channels != 2 || info.hz != 48000) return false;
            for (int i = 0; i < n; ++i) {
                left.push_back(pcm_[2 * i]);
                right.push_back(pcm_[2 * i + 1]);
            }
            return true;
        }
        return false;
    }

private:
    mp3dec_t dec_;
    const unsigned char* at_;
    size_t left_;
    float pcm_[MINIMP3_MAX_SAMPLES_PER_FRAME];
};

struct Install {
    Install() {
        hnl::concert::files() = {{HNL_FILE(0), HNL_FILE(1), HNL_FILE(2), HNL_FILE(3), HNL_FILE(4)}, HNL_FILE(5),
                                 [](const hnl::concert::Files::File& f) -> hnl::concert::Mp3* { return new Decoder(f); }};
    }
} const kInstall;

} // namespace
