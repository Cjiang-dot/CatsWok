#pragma once
#include <cairo.h>
#include <pango/pangocairo.h>
#include <pango/pangofc-fontmap.h>
#include <fontconfig/fontconfig.h>
#include <sys/mman.h>
#include <unistd.h>
#include <cerrno>
#include "core/embedded_fonts.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cwchar>
#include <string>
#include <vector>

// Cairo and Pango adapter for the drawing operations used by the pet and kitchen.
namespace cairodraw {
// Fontconfig takes a path. Keep anonymous RAM-backed files open while Pango
// can still resolve/rasterize them; no font files are installed on the host.
class EmbeddedFaces {
    int fd;
    static int load(embedded_fonts::Bytes bytes) {
        const int fd=memfd_create("catswok-font",MFD_CLOEXEC);
        if(fd<0)return -1;
        std::size_t done=0;
        while(done<bytes.size) {
            const auto n=write(fd,bytes.data+done,bytes.size-done);
            if(n<0 && errno==EINTR)continue;
            if(n<=0){close(fd);return -1;}
            done+=static_cast<std::size_t>(n);
        }
        const auto path="/proc/self/fd/"+std::to_string(fd);
        if(!FcConfigAppFontAddFile(nullptr,reinterpret_cast<const FcChar8*>(path.c_str()))){
            close(fd);return -1;
        }
        return fd;
    }
public:
    EmbeddedFaces():fd(load(embedded_fonts::sourceHanSans)) {
        auto* map=pango_cairo_font_map_get_default();
        if(PANGO_IS_FC_FONT_MAP(map))pango_fc_font_map_config_changed(PANGO_FC_FONT_MAP(map));
    }
    ~EmbeddedFaces(){if(fd>=0)close(fd);}
    EmbeddedFaces(const EmbeddedFaces&)=delete;
    EmbeddedFaces& operator=(const EmbeddedFaces&)=delete;
    const char* family() const {return fd>=0?"Source Han Sans CN":"sans-serif";}
};
inline const EmbeddedFaces& embeddedFaces(){static const EmbeddedFaces faces;return faces;}

using BYTE = unsigned char;
using REAL = float;
constexpr double radians = 3.14159265358979323846 / 180.;
constexpr int LineCapRound=1, LineJoinRound=1, LineJoinMiter=0, SmoothingModeAntiAlias=1, PixelOffsetModeHighQuality=1,
              TextRenderingHintAntiAliasGridFit=1, CombineModeIntersect=1, CombineModeExclude=2,
              FontStyleBold=1, UnitPixel=1, StringTrimmingEllipsisCharacter=1;

struct PointF {
    float X=0, Y=0;
    PointF(float x=0,float y=0):X(x),Y(y){}
    PointF operator+(PointF p) const {return {X+p.X,Y+p.Y};}
    PointF operator-(PointF p) const {return {X-p.X,Y-p.Y};}
};
struct RectF {
    float X,Y,Width,Height;
    RectF(float x=0,float y=0,float w=0,float h=0):X(x),Y(y),Width(w),Height(h){}
};
struct Color {
    double r,g,b,a;
    Color(BYTE alpha,BYTE red,BYTE green,BYTE blue):r(red/255.),g(green/255.),b(blue/255.),a(alpha/255.){}
};
struct Matrix {
    cairo_matrix_t value;
    Matrix(){cairo_matrix_init_identity(&value);}
    void Translate(float x,float y){cairo_matrix_translate(&value,x,y);}
    void Rotate(float angle){cairo_matrix_rotate(&value,angle*radians);}
    void Scale(float x,float y){cairo_matrix_scale(&value,x,y);}
    void Invert(){cairo_matrix_invert(&value);}
    void TransformPoints(PointF* points,int count) const {
        for(int i=0;i<count;++i){
            double x=points[i].X,y=points[i].Y;
            cairo_matrix_transform_point(&value,&x,&y);
            points[i]={float(x),float(y)};
        }
    }
};

constexpr int FillModeAlternate=0,FillModeWinding=1;
struct GraphicsPath {
    bool winding=false;
    void SetFillMode(int mode){winding=mode==FillModeWinding;}
    enum class Kind {move,line,curve,close};
    struct Segment {Kind kind; PointF points[3]{};};
    std::vector<Segment> segments;
    bool newFigure=true;
    PointF current;

    void StartFigure(){newFigure=true;}
    void start(PointF point){
        if(newFigure)segments.push_back({Kind::move,{point}});
        else if(current.X!=point.X || current.Y!=point.Y)segments.push_back({Kind::line,{point}});
        newFigure=false;current=point;
    }
    void AddLine(float x,float y,float u,float v){
        start({x,y});current={u,v};segments.push_back({Kind::line,{current}});
    }
    void AddBezier(PointF a,PointF b,PointF c,PointF d){
        start(a);segments.push_back({Kind::curve,{b,c,d}});current=d;
    }
    void AddBezier(float x,float y,float a,float b,float c,float d,float u,float v){
        AddBezier({x,y},{a,b},{c,d},{u,v});
    }
    void AddLines(const PointF* p,int n){
        if(n<=0)return;
        start(p[0]);
        for(int i=1;i<n;++i)segments.push_back({Kind::line,{p[i]}});
        current=p[n-1];
    }
    void CloseFigure(){segments.push_back({Kind::close,{}});StartFigure();}
    void AddPolygon(const PointF* p,int n){StartFigure();AddLines(p,n);CloseFigure();}
    void AddArc(float x,float y,float w,float h,float angle,float sweep){
        const int pieces=std::max(1,int(std::ceil(std::abs(sweep)/90)));
        const double step=sweep*radians/pieces, k=4./3*std::tan(step/4);
        const double rx=w/2.,ry=h/2.,cx=x+rx,cy=y+ry;
        double a=angle*radians;
        auto at=[&](double t){return PointF(float(cx+rx*std::cos(t)),float(cy+ry*std::sin(t)));};
        for(int i=0;i<pieces;++i){
            const double b=a+step;
            const auto from=at(a),to=at(b);
            AddBezier(from,{float(from.X-k*rx*std::sin(a)),float(from.Y+k*ry*std::cos(a))},
                       {float(to.X+k*rx*std::sin(b)),float(to.Y-k*ry*std::cos(b))},to);
            a=b;
        }
    }
    void AddPath(const GraphicsPath* other,bool connect){
        bool first=true;
        for(const auto& seg:other->segments){
            if(seg.kind==Kind::move){
                if(!first || !connect)StartFigure();
                start(seg.points[0]);
            }else{
                segments.push_back(seg);
                if(seg.kind==Kind::close)StartFigure();
                else current=seg.points[seg.kind==Kind::curve?2:0];
            }
            first=false;
        }
    }
    void Transform(const Matrix* matrix){
        for(auto& seg:segments){
            if(seg.kind!=Kind::close)matrix->TransformPoints(seg.points,seg.kind==Kind::curve?3:1);
        }
        matrix->TransformPoints(&current,1);
    }
    void append(cairo_t* cr) const {
        for(const auto& seg:segments){
            const auto* p=seg.points;
            switch(seg.kind){
            case Kind::move:cairo_move_to(cr,p[0].X,p[0].Y);break;
            case Kind::line:cairo_line_to(cr,p[0].X,p[0].Y);break;
            case Kind::curve:cairo_curve_to(cr,p[0].X,p[0].Y,p[1].X,p[1].Y,p[2].X,p[2].Y);break;
            case Kind::close:cairo_close_path(cr);break;
            }
        }
    }
};

struct SolidBrush {Color color;explicit SolidBrush(Color c):color(c){}};
struct LinearGradientBrush {
    cairo_pattern_t* pattern;
    LinearGradientBrush(PointF a,PointF b,Color,Color):pattern(cairo_pattern_create_linear(a.X,a.Y,b.X,b.Y)){
        cairo_pattern_set_extend(pattern,CAIRO_EXTEND_PAD);
    }
    LinearGradientBrush(const LinearGradientBrush&)=delete;
    ~LinearGradientBrush(){cairo_pattern_destroy(pattern);}
    void SetInterpolationColors(const Color* colors,const REAL* stops,int n){
        for(int i=0;i<n;++i){auto c=colors[i];cairo_pattern_add_color_stop_rgba(pattern,stops[i],c.r,c.g,c.b,c.a);}
    }
};
struct Pen {
    Color color;float width;Pen(Color c,float w):color(c),width(w){}
    cairo_line_join_t join=CAIRO_LINE_JOIN_ROUND;
    void SetStartCap(int){} void SetEndCap(int){}
    void SetLineJoin(int value){join=value==LineJoinMiter?CAIRO_LINE_JOIN_MITER:CAIRO_LINE_JOIN_ROUND;}
};
struct FontFamily {explicit FontFamily(const wchar_t*){}};
struct Font {
    float size;int style;
    Font(FontFamily*,float s,int weight,int,std::wstring_view={}):size(s),style(weight){}
};
struct StringFormat {bool ellipsis=false;void SetTrimming(int mode){ellipsis=mode==StringTrimmingEllipsisCharacter;}};

inline std::string utf8(const wchar_t* text,int length=-1){
    std::string result;
    const size_t size=length<0?std::wcslen(text):size_t(length);
    for(size_t i=0;i<size;++i){
        char buffer[6];
        int count=g_unichar_to_utf8(text[i],buffer);
        result.append(buffer,count);
    }
    return result;
}

struct Graphics {
    cairo_t* cr;
    explicit Graphics(cairo_t* context):cr(context){}
    int Save(){cairo_save(cr);return 0;}
    void Restore(int){cairo_restore(cr);}
    void TranslateTransform(float x,float y){cairo_translate(cr,x,y);}
    void ScaleTransform(float x,float y){cairo_scale(cr,x,y);}
    void RotateTransform(float a){cairo_rotate(cr,a*radians);}
    void MultiplyTransform(const Matrix* m){cairo_transform(cr,&m->value);}
    void SetSmoothingMode(int){cairo_set_antialias(cr,CAIRO_ANTIALIAS_DEFAULT);}
    void SetPixelOffsetMode(int){} void SetTextRenderingHint(int){}
    void source(Color c){cairo_set_source_rgba(cr,c.r,c.g,c.b,c.a);}
    void Clear(Color c){Save();cairo_set_operator(cr,CAIRO_OPERATOR_SOURCE);source(c);cairo_paint(cr);Restore(0);}
    void SetClip(const GraphicsPath* path,int mode){
        cairo_new_path(cr);
        if(mode==CombineModeExclude){
            double x,y,u,v;cairo_clip_extents(cr,&x,&y,&u,&v);cairo_rectangle(cr,x,y,u-x,v-y);
        }
        path->append(cr);cairo_set_fill_rule(cr,path->winding?CAIRO_FILL_RULE_WINDING:CAIRO_FILL_RULE_EVEN_ODD);cairo_clip(cr);
    }
    void SetClip(RectF r,int mode=CombineModeIntersect){
        if(mode==CombineModeExclude){
            GraphicsPath p;PointF corners[]={{r.X,r.Y},{r.X+r.Width,r.Y},{r.X+r.Width,r.Y+r.Height},{r.X,r.Y+r.Height}};
            p.AddPolygon(corners,4);SetClip(&p,mode);return;
        }
        cairo_new_path(cr);cairo_rectangle(cr,r.X,r.Y,r.Width,r.Height);cairo_clip(cr);
    }
    void stroke(const Pen* p){
        source(p->color);cairo_set_line_width(cr,p->width);
        cairo_set_line_cap(cr,CAIRO_LINE_CAP_ROUND);cairo_set_line_join(cr,p->join);cairo_stroke(cr);
    }
    void DrawPath(const Pen* p,const GraphicsPath* path){cairo_new_path(cr);path->append(cr);stroke(p);}
    void DrawRectangle(const Pen* p,float x,float y,float w,float h){cairo_new_path(cr);cairo_rectangle(cr,x,y,w,h);stroke(p);}
    void DrawLine(const Pen* p,float x,float y,float u,float v){cairo_new_path(cr);cairo_move_to(cr,x,y);cairo_line_to(cr,u,v);stroke(p);}
    void DrawBezier(const Pen* p,PointF a,PointF b,PointF c,PointF d){
        cairo_new_path(cr);cairo_move_to(cr,a.X,a.Y);cairo_curve_to(cr,b.X,b.Y,c.X,c.Y,d.X,d.Y);stroke(p);
    }
    void DrawLines(const Pen* p,const PointF* pts,int n){GraphicsPath path;path.AddLines(pts,n);DrawPath(p,&path);}
    void FillEllipse(const SolidBrush* b,float x,float y,float w,float h){
        if(w<=0 || h<=0)return;
        Save();cairo_translate(cr,x+w/2,y+h/2);cairo_scale(cr,w/2,h/2);
        cairo_new_path(cr);cairo_arc(cr,0,0,1,0,360*radians);source(b->color);cairo_fill(cr);Restore(0);
    }
    void FillPath(const SolidBrush* b,const GraphicsPath* path){
        cairo_new_path(cr);path->append(cr);source(b->color);cairo_set_fill_rule(cr,path->winding?CAIRO_FILL_RULE_WINDING:CAIRO_FILL_RULE_EVEN_ODD);cairo_fill(cr);
    }
    void FillPath(const LinearGradientBrush* b,const GraphicsPath* path){
        cairo_new_path(cr);path->append(cr);cairo_set_source(cr,b->pattern);cairo_fill(cr);
    }
    void FillPolygon(const SolidBrush* b,const PointF* p,int n){GraphicsPath path;path.AddPolygon(p,n);FillPath(b,&path);}

    PangoLayout* layout(const wchar_t* text,int length,const Font* font){
        PangoLayout* line=pango_cairo_create_layout(cr);
        auto* desc=pango_font_description_new();
        pango_font_description_set_family(desc,embeddedFaces().family());
        pango_font_description_set_absolute_size(desc,font->size*PANGO_SCALE);
        pango_font_description_set_weight(desc,font->style==FontStyleBold?PANGO_WEIGHT_BOLD:PANGO_WEIGHT_NORMAL);
        pango_layout_set_font_description(line,desc);pango_font_description_free(desc);
        const auto value=utf8(text,length);
        pango_layout_set_text(line,value.c_str(),int(value.size()));
        return line;
    }
    void MeasureString(const wchar_t* text,int length,const Font* font,PointF at,RectF* bounds){
        auto* line=layout(text,length,font);int w,h;pango_layout_get_pixel_size(line,&w,&h);
        *bounds={at.X,at.Y,float(w),float(h)};g_object_unref(line);
    }
    void DrawString(const wchar_t* text,int length,const Font* font,PointF at,const SolidBrush* b){
        auto* line=layout(text,length,font);
        source(b->color);cairo_move_to(cr,at.X,at.Y);pango_cairo_show_layout(cr,line);g_object_unref(line);
    }
    void DrawString(const wchar_t* text,int length,const Font* font,RectF rect,const StringFormat* format,const SolidBrush* b){
        if(rect.Width<=0 || rect.Height<=0)return;
        auto* line=layout(text,length,font);
        pango_layout_set_width(line,int(rect.Width*PANGO_SCALE));
        pango_layout_set_height(line,int(rect.Height*PANGO_SCALE));
        if(format->ellipsis)pango_layout_set_ellipsize(line,PANGO_ELLIPSIZE_END);
        Save();SetClip(rect);source(b->color);cairo_move_to(cr,rect.X,rect.Y);
        pango_cairo_show_layout(cr,line);Restore(0);g_object_unref(line);
    }
};
}
