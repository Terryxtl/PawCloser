#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace paw::vision {

// When to run palm detection for a second hand while the first is tracked.
// It costs about as much as tracking, so look now and then, but on every
// frame just after losing the second hand so that a gesture can carry on.
class PairSearch {
    std::uint64_t next = 0, last = 0;
public:
    static constexpr std::uint64_t interval = 400, recover = 250;
    bool due(std::uint64_t stamp) const {
        return stamp >= next || (last && stamp-last <= recover);
    }
    void searched(std::uint64_t stamp) { next = stamp+interval; }
    void paired(std::uint64_t stamp) { last = stamp; }
};

// When to look at the next camera frame: every frame at 30 FPS while a hand is
// in view and for a moment after, else now and then. Stamps step by about 16 ms,
// so the gap stays well below a frame. It still halves a 60 FPS camera.
class Sampling {
    std::uint64_t until = 0;
public:
    static constexpr std::uint64_t active = 20, idle = 250, linger = 900;
    std::uint64_t next(std::uint64_t stamp, bool found) {
        if (found) until = stamp+linger;
        return stamp+(stamp < until ? active : idle);
    }
};

class Tracker {
    struct Vec {
        double x, y;
        Vec operator+(Vec b) const { return {x+b.x, y+b.y}; }
        Vec operator-(Vec b) const { return {x-b.x, y-b.y}; }
        Vec operator*(double k) const { return {x*k, y*k}; }
        Vec rotate(Vec p) const { return {x*p.x-y*p.y, y*p.x+x*p.y}; }
        Vec inverse(Vec p) const { return {x*p.x+y*p.y, x*p.y-y*p.x}; }
    };

    static Vec rotation(Vec d) {
        double n = std::hypot(d.x, d.y);
        if (!std::isfinite(n) || !n) throw std::domain_error("Invalid hand direction");
        return {-d.y/n, d.x/n};
    }

    int width = 0, height = 0;
    Vec center{}, axis{};
    double side = 0;

    Vec padding() const {
        double size = (std::max)(width, height);
        return {(size-width)/2, (size-height)/2};
    }

    // Linear affine sampling: round row and column terms separately to
    // 10 fractional bits, then use 5-bit interpolation phases on byte RGB.
    void sample(const unsigned char* data, float* out, int size, Vec origin, Vec step,
                bool replicate) const {
        if (!data || !out || width <= 0 || height <= 0)
            throw std::invalid_argument("Invalid vision frame");
        auto pixel = [&](int x, int y, int c) -> int {
            if (x < 0 || y < 0 || x >= width || y >= height) {
                if (!replicate) return 0;
                x = std::clamp(x, 0, width-1);
                y = std::clamp(y, 0, height-1);
            }
            return data[(std::size_t(y)*width+x)*3+c];
        };
        auto fixed = [](double v) { return std::nearbyint(v*1024); };
        auto phase = [](double v, int limit) {
            return static_cast<long long>(std::clamp(std::floor((v+16)/32), -32., limit*32.));
        };
        for (int j=0; j<size; ++j) {
            double rowX = fixed(origin.x-step.y*j), rowY = fixed(origin.y+step.x*j);
            for (int i=0; i<size; ++i) {
                auto u = phase(rowX+fixed(step.x*i), width);
                auto v = phase(rowY+fixed(step.y*i), height);
                int x = int((u+32)/32-1), y = int((v+32)/32-1);
                int a = int((u+32)%32), b = int((v+32)%32);
                for (int c=2; c>=0; --c) {
                    int top = pixel(x,y,c)*(32-a)+pixel(x+1,y,c)*a;
                    int bottom = pixel(x,y+1,c)*(32-a)+pixel(x+1,y+1,c)*a;
                    *out++ = ((top*(32-b)+bottom*b+512)/1024)/255.f;
                }
            }
        }
    }

public:
    bool tracking() const { return side > 0; }

    void preparePalm(const unsigned char* bgr, int w, int h, float* tensor) {
        width = w;
        height = h;
        side = 0;
        sample(bgr, tensor, 192, padding()*-1, {(std::max)(w,h)/192.,0}, false);
    }

    // 2016 rows of 18 floats (center, extent, seven keypoints), one logit each.
    bool locate(const float* boxes, const float* logits, Tracker* second=nullptr) {
        if (second) *second = {};
        side = 0;
        if (!boxes || !logits || width <= 0 || height <= 0)
            throw std::invalid_argument("Missing palm inputs");
        constexpr int count = 2016;
        float weights[count];
        int best = -1;
        for (int i=0; i<count; ++i) {
            if (!std::isfinite(logits[i])) throw std::domain_error("Invalid palm logit");
            weights[i] = 1.f/(1.f+std::exp(-std::clamp(logits[i], -80.f, 80.f)));
            if (weights[i] >= .65f && (best < 0 || weights[i] > weights[best])) best = i;
        }
        if (best < 0) return false;

        struct Palm { Vec pos, extent, wrist, middle; };
        auto decode = [&](int i) {
            constexpr int split = 24*24*2;
            int n = i < split ? 24 : 12;
            int cell = i < split ? i/2 : (i-split)/6;
            double size = (std::max)(width,height);
            Vec anchor = Vec{cell%n+.5, cell/n+.5}*(size/n)-padding();
            const float* p = boxes+18*i;
            for (int k=0; k<18; ++k)
                if (!std::isfinite(p[k])) throw std::domain_error("Invalid palm box");
            if (p[2] <= 0 || p[3] <= 0) throw std::domain_error("Invalid palm size");
            auto pair = [&](int k) { return Vec{p[k],p[k+1]}*(size/192); };
            return Palm{anchor+pair(0), pair(2), anchor+pair(4), anchor+pair(8)};
        };
        float remaining[count]{};
        Palm ref = decode(best), sum{};
        double total = 0;
        auto overlap = [](double x, double w, double y, double h) {
            return (std::max)(0., (std::min)(x+w/2,y+h/2)-(std::max)(x-w/2,y-h/2));
        };
        for (int i=0; i<count; ++i) {
            double weight = weights[i];
            if (weight < .65f) continue;
            Palm p = decode(i);
            Vec a = ref.extent, b = p.extent;
            double area = overlap(ref.pos.x,a.x,p.pos.x,b.x)*overlap(ref.pos.y,a.y,p.pos.y,b.y);
            if (area <= .3*(a.x*a.y+b.x*b.y-area)) {
                if (second) remaining[i] = logits[i];
                continue;
            }
            total += weight;
            sum.pos = sum.pos+p.pos*weight;
            sum.extent = sum.extent+b*weight;
            sum.wrist = sum.wrist+p.wrist*weight;
            sum.middle = sum.middle+p.middle*weight;
        }
        if (second) {
            second->width = width;
            second->height = height;
            second->locate(boxes, remaining);
        }
        axis = rotation(sum.middle-sum.wrist);
        center = (sum.pos-axis.rotate({0,sum.extent.y*.5}))*(1/total);
        side = (std::max)(sum.extent.x,sum.extent.y)*2.6/total;
        return true;
    }

    void prepareHand(const unsigned char* bgr, int w, int h, float* tensor) {
        if (!tracking()) throw std::logic_error("Missing hand ROI");
        width = w;
        height = h;
        sample(bgr, tensor, 224, center-axis.rotate({side/2,side/2}), axis*(side/224), true);
    }

    bool finish(const float* raw, float presence, float right, float& score, float* points) {
        double size = side;
        side = 0;
        if (!raw || !points || size <= 0 || width <= 0 || height <= 0)
            throw std::invalid_argument("Missing hand inputs");
        if (!(presence >= 0 && presence <= 1 && right >= 0 && right <= 1))
            throw std::domain_error("Invalid hand probability");
        for (int i=0; i<63; ++i)
            if (!std::isfinite(raw[i])) throw std::domain_error("Invalid hand landmark");
        if (presence < .40f) return false;

        Vec xy[21];
        for (int i=0; i<21; ++i) {
            int k = 3*i;
            xy[i] = center+axis.rotate({raw[k]-112., raw[k+1]-112.})*(size/224);
            points[k] = float(xy[i].x/width);
            points[k+1] = float(xy[i].y/height);
            points[k+2] = float(raw[k+2]*(size/224)/(width*.4));
            for (int j=k; j<k+3; ++j)
                if (!std::isfinite(points[j])) throw std::domain_error("Hand landmark overflow");
        }
        axis = rotation((xy[5]+xy[9]*2+xy[13])*.25-xy[0]);
        Vec lo = axis.inverse(xy[0]), hi = lo;
        // Exclude fingertips so curling fingers do not shrink the crop.
        for (int i : {1,2,3,5,6,9,10,13,14,17,18}) {
            Vec p = axis.inverse(xy[i]);
            lo = {(std::min)(lo.x,p.x),(std::min)(lo.y,p.y)};
            hi = {(std::max)(hi.x,p.x),(std::max)(hi.y,p.y)};
        }
        Vec span = hi-lo;
        center = axis.rotate(lo+Vec{span.x*.5,span.y*.4});
        side = 2*(std::max)(span.x,span.y);
        score = right >= .5f ? right : right-1;
        return true;
    }
};

} // namespace paw::vision
