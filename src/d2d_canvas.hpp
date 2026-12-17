#pragma once
#include "drawing.hpp"
#include <d2d1_1.h>
#include <wrl/client.h>
#include <map>
#include <unordered_map>
#include <cstring>
#include <stdexcept>

namespace paw {
using Microsoft::WRL::ComPtr;
inline void check(HRESULT hr) {
    if(FAILED(hr)) throw hr;
}
inline D2D1_POINT_2F xy(Point p) { return {float(p.x),float(p.y)}; }
class D2DCanvas final : public Canvas {
    ID2D1DeviceContext* dc;
    ID2D1Factory* factory;
    ComPtr<ID2D1SolidColorBrush> solid;
    ComPtr<ID2D1StrokeStyle> rounded;
    using Gradient=ComPtr<ID2D1LinearGradientBrush>;
    std::map<std::pair<Color,Color>,Gradient> gradients;
    struct Key {
        std::array<Point,32> points{};
        size_t count=0;
        bool stroke=false;
        bool operator==(const Key& b) const {
            return count==b.count && stroke==b.stroke &&
                   std::memcmp(points.data(),b.points.data(),sizeof(Point)*count)==0;
        }
    };
    struct Hash {
        size_t operator()(const Key& k) const {
            size_t h=k.count*2+k.stroke;
            for(size_t i=0;i<k.count;i++) {
                h=h*131+std::hash<double>{}(k.points[i].x);
                h=h*131+std::hash<double>{}(k.points[i].y);
            }
            return h;
        }
    };
    std::unordered_map<Key,ComPtr<ID2D1PathGeometry>,Hash> paths;
    ID2D1Brush* brush(Ink i,double top,double bottom) {
        auto m=matrix;
        dc->SetTransform(D2D1::Matrix3x2F(float(m.u.x),float(m.u.y),float(m.v.x),
                                         float(m.v.y),float(m.o.x),float(m.o.y)));
        if(i.top==i.bottom || bottom-top<.001) {
            solid->SetColor(D2D1::ColorF(i.top,float(i.opacity)));
            return solid.Get();
        }
        auto& g=gradients[{i.top,i.bottom}];
        if(!g) {
            D2D1_GRADIENT_STOP colors[]={{0,D2D1::ColorF(i.top)},{1,D2D1::ColorF(i.bottom)}};
            ComPtr<ID2D1GradientStopCollection> stops;
            ID2D1RenderTarget* rt=dc;
            check(rt->CreateGradientStopCollection(colors,2,&stops));
            check(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(
                {0,0},{0,1}),stops.Get(),&g));
        }
        g->SetStartPoint({0,float(top)});
        g->SetEndPoint({0,float(bottom)});
        g->SetOpacity(float(i.opacity));
        return g.Get();
    }
public:
    D2DCanvas(ID2D1DeviceContext* d,ID2D1Factory* f):dc(d),factory(f) {
        check(dc->CreateSolidColorBrush(D2D1::ColorF(0u),&solid));
        auto props=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,
                                              D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
        check(factory->CreateStrokeStyle(props,nullptr,0,&rounded));
    }
    void oval(Point center,double rx,double ry,Ink ink) override {
        dc->FillEllipse(D2D1::Ellipse(xy(center),float(rx),float(ry)),brush(ink,center.y-ry,center.y+ry));
    }
    void clipBottom(double y) override {
        dc->SetTransform(D2D1::Matrix3x2F::Identity());
        Point corner=matrix({400,y});
        dc->PushAxisAlignedClip(D2D1::RectF(float(matrix.o.x),float(matrix.o.y),
                                float(corner.x),float(corner.y)),D2D1_ANTIALIAS_MODE_ALIASED);
    }
    void endClip() override { dc->PopAxisAlignedClip(); }
    void path(Points pts,Ink ink,double width=0) override {
        Key k;
        if(pts.size()%3!=1 || pts.size()>k.points.size()) throw HRESULT(E_INVALIDARG);
        k.stroke=width>0;
        k.count=pts.size();
        std::copy(pts.begin(),pts.end(),k.points.begin());
        auto bounds=std::minmax_element(pts.begin(),pts.end(),[](Point a,Point b){return a.y<b.y;});
        auto paint=brush(ink,bounds.first->y,bounds.second->y);
        auto it=paths.find(k);
        ComPtr<ID2D1PathGeometry> geometry;
        if(it==paths.end()){
            check(factory->CreatePathGeometry(&geometry));
            ComPtr<ID2D1GeometrySink> sink;
            check(geometry->Open(&sink));
            sink->BeginFigure(xy(*pts.begin()),width?D2D1_FIGURE_BEGIN_HOLLOW:D2D1_FIGURE_BEGIN_FILLED);
            for(auto p=pts.begin()+1;p!=pts.end();p+=3)
                sink->AddBezier(D2D1::BezierSegment(xy(p[0]),xy(p[1]),xy(p[2])));
            sink->EndFigure(width?D2D1_FIGURE_END_OPEN:D2D1_FIGURE_END_CLOSED);
            check(sink->Close());
            // Bound the lifetime of transient arm and tail curves.
            if(paths.size()>=512) paths.clear();
            paths.emplace(k,geometry);
        } else geometry=it->second;
        if(width) dc->DrawGeometry(geometry.Get(),paint,float(width),rounded.Get());
        else dc->FillGeometry(geometry.Get(),paint);
    }
};
}
