#pragma once
#include "drawing.hpp"
#include <d2d1_1.h>
#include <wrl/client.h>
#include <map>
#include <unordered_map>
#include <cstring>
#include <tuple>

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
    std::map<std::tuple<Color,Color,bool>,ComPtr<ID2D1RadialGradientBrush>> radials;
    ComPtr<ID2D1BitmapBrush> tooth;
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
    struct Entry {
        ComPtr<ID2D1PathGeometry> geometry;
        size_t seen;
    };
    size_t serial=0;
    std::unordered_map<Key,Entry,Hash> paths;
    void transform() {
        auto m=matrix;
        dc->SetTransform(D2D1::Matrix3x2F(float(m.u.x),float(m.u.y),float(m.v.x),
                                         float(m.v.y),float(m.o.x),float(m.o.y)));
    }
    ID2D1Brush* brush(Ink i,double top,double bottom) {
        transform();
        if(i.grain) {
            tooth->SetOpacity(float(i.opacity));
            return tooth.Get();
        }
        if(i.radius.x>0) {
            auto& g=radials[{i.top,i.bottom,i.fade}];
            if(!g) {
                D2D1_GRADIENT_STOP colors[]={{0,D2D1::ColorF(i.top)},{1,D2D1::ColorF(i.bottom,i.fade?0.f:1.f)}};
                ComPtr<ID2D1GradientStopCollection> stops;
                ID2D1RenderTarget* rt=dc;
                check(rt->CreateGradientStopCollection(colors,2,&stops));
                check(rt->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(
                    {0,0},{0,0},1,1),stops.Get(),&g));
            }
            g->SetCenter(xy(i.center));
            g->SetRadiusX(float(i.radius.x)); g->SetRadiusY(float(i.radius.y));
            g->SetOpacity(float(i.opacity));
            return g.Get();
        }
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
        std::array<unsigned,64*64> tile{};
        for(unsigned i=0;i<tile.size();i++) {
            unsigned v=fleck(i%64,i/64);
            // Premultiplied BGRA. Dark fibres and warm highlights alternate.
            tile[i]=v<128 ? ((128-v)/6)<<24 : ((v-128)/15)*0x01010101u;
        }
        ComPtr<ID2D1Bitmap> bitmap;
        ID2D1RenderTarget* rt=dc;
        auto format=D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED);
        check(rt->CreateBitmap({64,64},tile.data(),64*4,D2D1::BitmapProperties(format),&bitmap));
        auto wrap=D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_WRAP,D2D1_EXTEND_MODE_WRAP);
        check(rt->CreateBitmapBrush(bitmap.Get(),wrap,&tooth));
        tooth->SetTransform(D2D1::Matrix3x2F::Scale(.68f,.68f));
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
    ComPtr<ID2D1PathGeometry> curve(Points pts,bool stroke) {
        Key k;
        if(pts.size()%3!=1 || pts.size()>k.points.size()) throw HRESULT(E_INVALIDARG);
        k.stroke=stroke;
        k.count=pts.size();
        std::copy(pts.begin(),pts.end(),k.points.begin());
        ++serial;
        auto it=paths.find(k);
        ComPtr<ID2D1PathGeometry> geometry;
        if(it==paths.end()){
            check(factory->CreatePathGeometry(&geometry));
            ComPtr<ID2D1GeometrySink> sink;
            check(geometry->Open(&sink));
            sink->BeginFigure(xy(*pts.begin()),stroke?D2D1_FIGURE_BEGIN_HOLLOW:D2D1_FIGURE_BEGIN_FILLED);
            for(auto p=pts.begin()+1;p!=pts.end();p+=3)
                sink->AddBezier(D2D1::BezierSegment(xy(p[0]),xy(p[1]),xy(p[2])));
            sink->EndFigure(stroke?D2D1_FIGURE_END_OPEN:D2D1_FIGURE_END_CLOSED);
            check(sink->Close());
            // Keep the desk and facial contours hot while ageing out old poses.
            if(paths.size()>=768) {
                for(auto old=paths.begin();old!=paths.end();) {
                    if(serial-old->second.seen>480) old=paths.erase(old);
                    else ++old;
                }
            }
            paths.emplace(k,Entry{geometry,serial});
        } else {
            it->second.seen=serial;
            geometry=it->second.geometry;
        }
        return geometry;
    }
    void clipShape(Points pts) override {
        transform();
        auto mask=curve(pts,false);
        auto layer=D2D1::LayerParameters1(D2D1::InfiniteRect(),mask.Get());
        dc->PushLayer(layer,nullptr);
    }
    void endShape() override { dc->PopLayer(); }
    void path(Points pts,Ink ink,double width=0) override {
        auto geometry=curve(pts,width>0);
        auto bounds=std::minmax_element(pts.begin(),pts.end(),[](Point a,Point b){return a.y<b.y;});
        auto paint=brush(ink,bounds.first->y,bounds.second->y);
        if(width) dc->DrawGeometry(geometry.Get(),paint,float(width),rounded.Get());
        else dc->FillGeometry(geometry.Get(),paint);
    }
};
}
