#pragma once
#include "model.hpp"
namespace paw::npr {
struct View {
    float cosine,sine,tilt,lift;
    explicit View(float angle,float elevation=.115f)
      :cosine(std::cos(angle)),sine(std::sin(angle)),
       tilt(std::cos(elevation)),lift(std::sin(elevation)){}
    Vec rotate(Vec p) const {
        float z=p.z*cosine-p.x*sine;
        return {p.x*cosine+p.z*sine,p.y*tilt-z*lift,p.y*lift+z*tilt};
    }
    Vec project(Vec p) const {
        auto q=rotate(p-Vec{0,150,0});
        return {200+q.x,170-q.y,256-q.z};
    }
};
} // namespace paw::npr
