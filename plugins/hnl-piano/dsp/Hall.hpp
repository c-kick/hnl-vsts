// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// The concert hall around the Concert Grand: a measured response (concert/hall.wav) of 3.4 seconds,
// from either side of the piano to either ear, so four paths. The direct sound is part of it. It
// was made for the recordings as they are, with the bass on the right, and turns the sides round: in
// the hall the bass is on the left. Here the recordings are turned when they are loaded, so that the
// bass is on the left without the hall too, and the paths of the response are named to match.
//
// The sound is folded with it in three pieces, so that nothing comes late and the work stays even:
// the first 64 samples one by one, up to 2048 in blocks of 64, the rest in blocks of 1024 whose work
// is spread over the 1024 samples before its result is due. Above 64 kHz the hall runs at a half, a
// quarter or an eighth of the rate. The silence before the direct sound is cut off, and dry() gives
// the piano without the hall at the same moment, so that the two can be mixed.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include "Concert.hpp"

namespace hnl {

/** Complex Fourier transform of a power of two, in place. The inverse is not scaled. */
class HallFft {
public:
    explicit HallFft(int size) : n_(size), re_(size / 2), im_(size / 2), swap_(size) {
        const double pi = 3.14159265358979323846;
        for (int i = 0; i < n_ / 2; ++i) {
            re_[i] = static_cast<float>(std::cos(2.0 * pi * i / n_));
            im_[i] = static_cast<float>(-std::sin(2.0 * pi * i / n_));
        }
        for (int i = 1, j = 0; i < n_; ++i) {
            int bit = n_ >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            swap_[i] = j;
        }
    }
    void forward(float* re, float* im) const {
        for (int i = 1; i < n_; ++i)
            if (i < swap_[i]) { std::swap(re[i], re[swap_[i]]); std::swap(im[i], im[swap_[i]]); }
        for (int half = 1, step = n_ / 2; half < n_; half *= 2, step /= 2)
            for (int at = 0; at < n_; at += 2 * half)
                for (int k = 0; k < half; ++k) {
                    const float c = re_[k * step], s = im_[k * step];
                    const int a = at + k, b = a + half;
                    const float x = re[b] * c - im[b] * s, y = re[b] * s + im[b] * c;
                    re[b] = re[a] - x; im[b] = im[a] - y;
                    re[a] += x; im[a] += y;
                }
    }
    void inverse(float* re, float* im) const { forward(im, re); }

private:
    int n_;
    std::vector<float> re_, im_;
    std::vector<int> swap_;
};

/** The response, at one sample rate, cut up and transformed. Shared by all pianos at that rate. */
struct HallResponse {
    static constexpr int kHead = 64, kSmall = 64, kLarge = 1024, kLargeFrom = 2048;
    static constexpr int kSmallParts = (kLargeFrom - kHead) / kSmall;
    static constexpr int kTrim = 104;         // samples at 48 kHz cut off the start
    static constexpr double kDirect = 120.5;  // where the direct sound lies in the file

    std::vector<float> head[4];          // paths: left to left, left to right, right to left, right to right (in the file: 2, 3, 0, 1, see above)
    std::vector<float> small[4], large[4]; // per part: kSmall + 1 (or kLarge + 1) real parts, then as many imaginary ones
    int largeParts = 0;

    /** Null without the recordings. `rate` is the one the hall runs at. Takes some tens of milliseconds the first time. */
    static std::shared_ptr<const HallResponse> get(double rate) {
        static std::mutex lock;
        static std::map<long, std::weak_ptr<const HallResponse>> made;
        std::lock_guard<std::mutex> guard(lock);
        std::weak_ptr<const HallResponse>& slot = made[std::lround(rate)];
        std::shared_ptr<const HallResponse> r = slot.lock();
        if (!r) {
            auto fresh = std::make_shared<HallResponse>();
            if (!fresh->build(rate)) return nullptr;
            r = fresh;
            slot = r;
        }
        return r;
    }

private:
    bool build(double rate) {
        const concert::Files::File& f = concert::files().hall;
        if (f.data == nullptr || f.size < 44) return false;
        // The one WAV file there is: 48 kHz, four channels, 32-bit float.
        const unsigned char* pcm = nullptr;
        size_t bytes = 0;
        bool right = false;
        for (size_t at = 12; at + 8 <= f.size;) {
            uint32_t size;
            std::memcpy(&size, f.data + at + 4, 4);
            if (size > f.size - at - 8) break;
            if (!std::memcmp(f.data + at, "fmt ", 4) && size >= 16) {
                uint16_t v[2], bits;
                uint32_t hz;
                std::memcpy(v, f.data + at + 8, 4);
                std::memcpy(&hz, f.data + at + 12, 4);
                std::memcpy(&bits, f.data + at + 22, 2);
                right = v[0] == 3 && v[1] == 4 && hz == 48000 && bits == 32;
            } else if (!std::memcmp(f.data + at, "data", 4)) {
                pcm = f.data + at + 8;
                bytes = size;
            }
            at += 8 + size + (size & 1);
        }
        if (!right || pcm == nullptr) return false;
        const int frames = static_cast<int>(bytes / 16) - kTrim;
        if (frames < 1) return false;

        const double ratio = 48000.0 / rate, top = std::min(1.0, 1.0 / ratio); // recorded samples per sample here
        const int length = static_cast<int>(frames / ratio);
        largeParts = std::max(0, (length - kLargeFrom + kLarge - 1) / kLarge);
        const int padded = kLargeFrom + largeParts * kLarge;
        const double pi = 3.14159265358979323846;
        std::vector<float> in(static_cast<size_t>(frames)), path(static_cast<size_t>(padded));
        const HallFft smallFft(2 * kSmall), largeFft(2 * kLarge);
        for (int p = 0; p < 4; ++p) {
            for (int i = 0; i < frames; ++i) std::memcpy(&in[i], pcm + 16 * static_cast<size_t>(i + kTrim) + 4 * (p ^ 2), 4);
            std::fill(path.begin(), path.end(), 0.0f);
            const double reach = 16.0 / top;
            for (int n = 0; n < length; ++n) {
                if (ratio == 1.0) { path[n] = in[n]; continue; }
                const double at = n * ratio;
                double sum = 0.0;
                for (int i = std::max(0, static_cast<int>(std::ceil(at - reach))); i < frames && i <= at + reach; ++i) {
                    const double t = i - at, w = 0.5 + 0.5 * std::cos(pi * t / reach), a = pi * top * t;
                    sum += in[i] * w * (std::fabs(a) < 1e-9 ? 1.0 : std::sin(a) / a);
                }
                path[n] = static_cast<float>(sum * top * ratio); // as loud at every rate
            }
            head[p].assign(path.begin(), path.begin() + kHead);
            cut(path.data() + kHead, kSmallParts, kSmall, smallFft, small[p]);
            cut(path.data() + kLargeFrom, largeParts, kLarge, largeFft, large[p]);
        }
        return true;
    }

    static void cut(const float* x, int parts, int size, const HallFft& fft, std::vector<float>& out) {
        const int bins = size + 1;
        out.assign(static_cast<size_t>(parts) * 2 * bins, 0.0f);
        std::vector<float> re(2 * size), im(2 * size);
        for (int p = 0; p < parts; ++p) {
            std::fill(re.begin(), re.end(), 0.0f);
            std::fill(im.begin(), im.end(), 0.0f);
            // Scaled here for the inverse transform, which does not do it.
            for (int i = 0; i < size; ++i) re[i] = x[p * size + i] / static_cast<float>(2 * size);
            fft.forward(re.data(), im.data());
            float* const to = out.data() + static_cast<size_t>(p) * 2 * bins;
            std::copy(re.begin(), re.begin() + bins, to);
            std::copy(im.begin(), im.begin() + bins, to + bins);
        }
    }
};

class Hall {
public:
    void prepare(double fs) {
        split_ = 1;
        while (split_ < 8 && fs / split_ > 64000.0) split_ *= 2;
        rate_ = fs / split_;
        response_ = HallResponse::get(rate_);
        if (!response_) return;
        small_.prepare(HallResponse::kSmall, HallResponse::kSmallParts);
        large_.prepare(HallResponse::kLarge, response_->largeParts);
        taps_.assign(static_cast<size_t>(32 * split_ + 1), 0.0);
        const int mid = 16 * split_;
        double sum = 0.0;
        for (int i = 0; i <= 2 * mid; ++i) {
            const double t = i - mid, a = kPi_ * 0.9 * t / split_, w = 0.42 + 0.5 * std::cos(kPi_ * t / (mid + 1)) + 0.08 * std::cos(2.0 * kPi_ * t / (mid + 1));
            taps_[i] = w * (i == mid ? 1.0 : std::sin(a) / a);
            sum += taps_[i];
        }
        for (double& t : taps_) t /= sum;
        for (auto& d : down_) d.assign(2 * taps_.size(), 0.0);
        const double late = (R::kDirect - R::kTrim) / 48000.0 * fs + (split_ > 1 ? 32.0 * split_ : 0.0);
        for (auto& d : dry_) d.assign(static_cast<size_t>(std::max(1L, std::lround(late))), 0.0);
        delay_ = std::max(1, static_cast<int>(std::lround(0.043 * rate_)));
        for (auto& d : late_) d.assign(static_cast<size_t>(delay_), 0.0f);
        reset();
    }

    bool ready() const { return response_ != nullptr; }
    /** How long the hall rings on after the last sound, in seconds, with some to spare. */
    static constexpr double kSeconds = 3.6;

    void reset() {
        if (!response_) return;
        small_.reset();
        large_.reset();
        for (auto& h : headIn_) std::fill(std::begin(h), std::end(h), 0.0f);
        for (auto& d : down_) std::fill(d.begin(), d.end(), 0.0);
        for (auto& d : late_) std::fill(d.begin(), d.end(), 0.0f);
        for (auto& d : dry_) std::fill(d.begin(), d.end(), 0.0);
        dryAt_ = 0;
        for (auto& u : up_) std::fill(std::begin(u), std::end(u), 0.0);
        at_ = block_ = headAt_ = lateAt_ = downAt_ = phase_ = upAt_ = 0;
    }

    /** The piano without the hall, as late as the direct sound in the hall: a third of a millisecond, or one above 64 kHz. */
    void dry(double& l, double& r) {
        std::swap(l, dry_[0][dryAt_]);
        std::swap(r, dry_[1][dryAt_]);
        if (++dryAt_ == dry_[0].size()) dryAt_ = 0;
    }

    /** The piano in the hall. `more`: level of a second, later return of it, as from the back of the hall. */
    void process(double l, double r, double more, double& wl, double& wr) {
        if (split_ == 1) {
            float a, b;
            tick(static_cast<float>(l), static_cast<float>(r), static_cast<float>(more), a, b);
            wl = a;
            wr = b;
            return;
        }
        const int n = static_cast<int>(taps_.size());
        downAt_ = downAt_ == 0 ? n - 1 : downAt_ - 1;
        down_[0][downAt_] = down_[0][downAt_ + n] = l;
        down_[1][downAt_] = down_[1][downAt_ + n] = r;
        if (phase_ == 0) {
            double x[2] = {0.0, 0.0};
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i) x[c] += taps_[i] * down_[c][downAt_ + i];
            float a, b;
            tick(static_cast<float>(x[0]), static_cast<float>(x[1]), static_cast<float>(more), a, b);
            upAt_ = (upAt_ + kUp - 1) % kUp;
            up_[0][upAt_] = a;
            up_[1][upAt_] = b;
        }
        wl = wr = 0.0;
        for (int i = phase_, j = upAt_; i < n; i += split_, j = j + 1 == kUp ? 0 : j + 1) {
            wl += taps_[i] * up_[0][j];
            wr += taps_[i] * up_[1][j];
        }
        wl *= split_;
        wr *= split_;
        if (++phase_ == split_) phase_ = 0;
    }

private:
    static constexpr double kPi_ = 3.14159265358979323846;
    static constexpr int kUp = 33;
    typedef HallResponse R;

    /** One size of block: what came in, transformed, and the sum over all parts of the response. */
    struct Stage {
        int size = 0, bins = 0, parts = 0, newest = 0;
        std::unique_ptr<HallFft> fft;
        std::vector<float> in[2], past, re, im, sum, out[2];

        void prepare(int blockSize, int count) {
            if (size != blockSize) fft = std::make_unique<HallFft>(2 * blockSize);
            size = blockSize;
            bins = blockSize + 1;
            parts = count;
            for (auto& v : in) v.assign(static_cast<size_t>(2 * size), 0.0f);
            for (auto& v : out) v.assign(static_cast<size_t>(size), 0.0f);
            past.assign(static_cast<size_t>(parts) * 4 * bins, 0.0f);
            re.assign(static_cast<size_t>(2 * size), 0.0f);
            im = re;
            sum.assign(static_cast<size_t>(4 * bins), 0.0f);
        }
        void reset() {
            for (auto& v : in) std::fill(v.begin(), v.end(), 0.0f);
            for (auto& v : out) std::fill(v.begin(), v.end(), 0.0f);
            std::fill(past.begin(), past.end(), 0.0f);
            std::fill(sum.begin(), sum.end(), 0.0f);
            newest = 0;
        }
        /** The block just filled (the second half of `in`) becomes the newest, and makes room. */
        void take() {
            if (parts == 0) return;
            newest = newest == 0 ? parts - 1 : newest - 1;
            // Left and right in one transform, told apart afterwards.
            std::copy(in[0].begin(), in[0].end(), re.begin());
            std::copy(in[1].begin(), in[1].end(), im.begin());
            fft->forward(re.data(), im.data());
            float* const lr = past.data() + static_cast<size_t>(newest) * 4 * bins;
            float *const li = lr + bins, *const rr = li + bins, *const ri = rr + bins;
            for (int k = 0; k < bins; ++k) {
                const int m = k == 0 ? 0 : 2 * size - k;
                lr[k] = 0.5f * (re[k] + re[m]);
                li[k] = 0.5f * (im[k] - im[m]);
                rr[k] = 0.5f * (im[k] + im[m]);
                ri[k] = 0.5f * (re[m] - re[k]);
            }
            for (auto& v : in) std::copy(v.begin() + size, v.end(), v.begin());
            std::fill(sum.begin(), sum.end(), 0.0f);
        }
        void add(const std::vector<float>* h, int from, int to) {
            float *const a = sum.data(), *const b = a + bins, *const c = b + bins, *const d = c + bins;
            for (int p = from; p < to; ++p) {
                const int slot = newest + p < parts ? newest + p : newest + p - parts;
                const float* const lr = past.data() + static_cast<size_t>(slot) * 4 * bins;
                const float *const li = lr + bins, *const rr = li + bins, *const ri = rr + bins;
                const size_t at = static_cast<size_t>(p) * 2 * bins;
                mix(a, b, lr, li, h[0].data() + at, rr, ri, h[2].data() + at);
                mix(c, d, lr, li, h[1].data() + at, rr, ri, h[3].data() + at);
            }
        }
        void mix(float* __restrict re, float* __restrict im, const float* __restrict lr, const float* __restrict li, const float* __restrict h,
                 const float* __restrict rr, const float* __restrict ri, const float* __restrict g) const {
            const float* const __restrict hi = h + bins;
            const float* const __restrict gi = g + bins;
            for (int k = 0; k < bins; ++k) {
                re[k] += lr[k] * h[k] - li[k] * hi[k] + rr[k] * g[k] - ri[k] * gi[k];
                im[k] += lr[k] * hi[k] + li[k] * h[k] + rr[k] * gi[k] + ri[k] * g[k];
            }
        }
        /** Turns the sum into the next block of output. */
        void give() {
            if (parts == 0) return;
            const float *const a = sum.data(), *const b = a + bins, *const c = b + bins, *const d = c + bins;
            for (int k = 0; k < bins; ++k) { // left + i right
                re[k] = a[k] - d[k];
                im[k] = b[k] + c[k];
                if (k > 0 && k < size) {
                    re[2 * size - k] = a[k] + d[k];
                    im[2 * size - k] = c[k] - b[k];
                }
            }
            fft->inverse(re.data(), im.data());
            std::copy(re.begin() + size, re.end(), out[0].begin());
            std::copy(im.begin() + size, im.end(), out[1].begin());
        }
    };

    void tick(float l, float r, float more, float& wl, float& wr) {
        headAt_ = headAt_ == 0 ? R::kHead - 1 : headAt_ - 1;
        headIn_[0][headAt_] = headIn_[0][headAt_ + R::kHead] = l;
        headIn_[1][headAt_] = headIn_[1][headAt_ + R::kHead] = r;
        const float *const x = headIn_[0] + headAt_, *const y = headIn_[1] + headAt_;
        const std::vector<float>* const h = response_->head;
        float a = 0.0f, b = 0.0f;
        for (int i = 0; i < R::kHead; ++i) {
            a += x[i] * h[0][i] + y[i] * h[2][i];
            b += x[i] * h[1][i] + y[i] * h[3][i];
        }
        const int slow = block_ * R::kSmall + at_;
        a += small_.out[0][at_] + large_.out[0][slow];
        b += small_.out[1][at_] + large_.out[1][slow];
        small_.in[0][R::kSmall + at_] = l;
        small_.in[1][R::kSmall + at_] = r;
        large_.in[0][R::kLarge + slow] = l;
        large_.in[1][R::kLarge + slow] = r;
        if (++at_ == R::kSmall) {
            at_ = 0;
            small_.take();
            small_.add(response_->small, 0, small_.parts);
            small_.give();
            // The large blocks: one step of sixteen. The last hands over what the next 1024 samples need.
            const int n = large_.parts;
            if (block_ < kSteps - 1) large_.add(response_->large, n * block_ / (kSteps - 1), n * (block_ + 1) / (kSteps - 1));
            if (++block_ == kSteps) {
                block_ = 0;
                large_.give();
                large_.take();
            }
        }
        wl = a + more * late_[0][lateAt_];
        wr = b + more * late_[1][lateAt_];
        late_[0][lateAt_] = a;
        late_[1][lateAt_] = b;
        if (++lateAt_ == delay_) lateAt_ = 0;
    }

    static constexpr int kSteps = R::kLarge / R::kSmall;

    std::shared_ptr<const HallResponse> response_;
    Stage small_, large_;
    float headIn_[2][2 * R::kHead] = {};
    std::vector<float> late_[2];
    std::vector<double> taps_, down_[2], dry_[2];
    size_t dryAt_ = 0;
    double up_[2][kUp] = {};
    double rate_ = 48000.0;
    int split_ = 1, delay_ = 1, at_ = 0, block_ = 0, headAt_ = 0, lateAt_ = 0, downAt_ = 0, phase_ = 0, upAt_ = 0;
};

} // namespace hnl
