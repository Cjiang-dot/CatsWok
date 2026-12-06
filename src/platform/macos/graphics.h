#pragma once
#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
#include "core/embedded_fonts.h"
#include <cmath>
#include <array>

// Core Graphics implementation of the small drawing interface used by art.h.
namespace macdraw {
using BYTE=unsigned char;
using REAL=float;
struct PointF {
    float X,Y;
    PointF(float x=0,float y=0):X(x),Y(y){}
    PointF operator+(PointF p) const {return {X+p.X,Y+p.Y};}
    PointF operator-(PointF p) const {return {X-p.X,Y-p.Y};}
    operator CGPoint() const {return CGPointMake(X,Y);}
};
struct RectF {
    float X,Y,Width,Height;
    RectF(float x=0,float y=0,float w=0,float h=0):X(x),Y(y),Width(w),Height(h){}
    operator CGRect() const {return CGRectMake(X,Y,Width,Height);}
};
struct Color {
    CGFloat r=0,g=0,b=0,a=0;
    Color()=default;
    Color(BYTE alpha,BYTE red,BYTE green,BYTE blue)
        :r(red/255.),g(green/255.),b(blue/255.),a(alpha/255.){}
};
constexpr int LineCapRound=1,LineJoinRound=1,LineJoinMiter=0,SmoothingModeAntiAlias=1,
    PixelOffsetModeHighQuality=1,TextRenderingHintAntiAliasGridFit=1,
    CombineModeIntersect=1,CombineModeExclude=2,FontStyleBold=1,UnitPixel=1;

struct Matrix {
    CGAffineTransform t=CGAffineTransformIdentity;
    void Translate(float x,float y){t=CGAffineTransformTranslate(t,x,y);}
    void Scale(float x,float y){t=CGAffineTransformScale(t,x,y);}
    void Rotate(float a){t=CGAffineTransformRotate(t,a*M_PI/180.);}
    void Invert(){t=CGAffineTransformInvert(t);}
    void TransformPoints(PointF* p,int n) const {
        for(int i=0;i<n;i++){CGPoint q=CGPointApplyAffineTransform(p[i],t);p[i]={float(q.x),float(q.y)};}
    }
};

constexpr int FillModeAlternate=0,FillModeWinding=1;
struct GraphicsPath {
    bool winding=false;
    void SetFillMode(int mode){winding=mode==FillModeWinding;}
    CGMutablePathRef path=CGPathCreateMutable();
    bool newFigure=false;
    GraphicsPath()=default;
    GraphicsPath(const GraphicsPath&)=delete;
    ~GraphicsPath(){CGPathRelease(path);}
    void StartFigure(){newFigure=true;}
    void start(PointF p) {
        if(newFigure || CGPathIsEmpty(path)) CGPathMoveToPoint(path,nullptr,p.X,p.Y);
        else if(!CGPointEqualToPoint(CGPathGetCurrentPoint(path),p))CGPathAddLineToPoint(path,nullptr,p.X,p.Y);
        newFigure=false;
    }
    void AddLine(float x,float y,float x2,float y2){start({x,y});CGPathAddLineToPoint(path,nullptr,x2,y2);}
    void AddBezier(PointF a,PointF b,PointF c,PointF d){
        start(a);CGPathAddCurveToPoint(path,nullptr,b.X,b.Y,c.X,c.Y,d.X,d.Y);
    }
    void AddBezier(float a,float b,float c,float d,float e,float f,float g,float h){
        AddBezier({a,b},{c,d},{e,f},{g,h});
    }
    void AddLines(const PointF* p,int n){start(p[0]);for(int i=1;i<n;i++)CGPathAddLineToPoint(path,nullptr,p[i].X,p[i].Y);}
    void AddPolygon(const PointF* p,int n){AddLines(p,n);CloseFigure();}
    void AddArc(float x,float y,float w,float h,float a,float sweep) {
        if(w<=0 || h<=0)return;
        const auto ellipse=CGAffineTransformMake(w/2,0,0,h/2,x+w/2,y+h/2);
        const double angle=a*M_PI/180.;
        if(newFigure){
            CGPathMoveToPoint(path,&ellipse,std::cos(angle),std::sin(angle));
            newFigure=false;
        }
        CGPathAddArc(path,&ellipse,0,0,1,angle,(a+sweep)*M_PI/180.,sweep<0);
    }
    void CloseFigure(){CGPathCloseSubpath(path);StartFigure();}
    void AddPath(GraphicsPath* other,bool connect){
        if(!connect){CGPathAddPath(path,nullptr,other->path);newFigure=other->newFigure;return;}
        CGPathApply(other->path,this,[](void* context,const CGPathElement* e){
            auto& dst=*static_cast<GraphicsPath*>(context);
            const auto* p=e->points;
            switch(e->type){
            case kCGPathElementMoveToPoint:dst.start({float(p[0].x),float(p[0].y)});break;
            case kCGPathElementAddLineToPoint:CGPathAddLineToPoint(dst.path,nullptr,p[0].x,p[0].y);break;
            case kCGPathElementAddQuadCurveToPoint:CGPathAddQuadCurveToPoint(dst.path,nullptr,p[0].x,p[0].y,p[1].x,p[1].y);break;
            case kCGPathElementAddCurveToPoint:CGPathAddCurveToPoint(dst.path,nullptr,p[0].x,p[0].y,p[1].x,p[1].y,p[2].x,p[2].y);break;
            case kCGPathElementCloseSubpath:dst.CloseFigure();break;
            }
        });
    }
    void Transform(Matrix* m){auto next=CGPathCreateMutableCopyByTransformingPath(path,&m->t);CGPathRelease(path);path=next;}
};
struct SolidBrush {Color color;explicit SolidBrush(Color c):color(c){}};
struct LinearGradientBrush {
    PointF a,b;std::array<CGFloat,16> rgba{};std::array<CGFloat,4> offsets{};
    LinearGradientBrush(PointF from,PointF to,Color,Color):a(from),b(to){}
    void SetInterpolationColors(Color* c,REAL* stops,int n){
        for(int i=0;i<n;i++){rgba[4*i]=c[i].r;rgba[4*i+1]=c[i].g;rgba[4*i+2]=c[i].b;rgba[4*i+3]=c[i].a;offsets[i]=stops[i];}
    }
};
struct Pen {Color color;float width;Pen(Color c,float w):color(c),width(w){}
    CGLineJoin join=kCGLineJoinRound;
    void SetStartCap(int){} void SetEndCap(int){}
    void SetLineJoin(int value){join=value==LineJoinMiter?kCGLineJoinMiter:kCGLineJoinRound;}
};
struct FontFamily {explicit FontFamily(const wchar_t*){}};
struct EmbeddedFace {
    CGFontRef font=nullptr;
    explicit EmbeddedFace(embedded_fonts::Bytes bytes) {
        auto data=CGDataProviderCreateWithData(nullptr,bytes.data,bytes.size,nullptr);
        if(data){font=CGFontCreateWithDataProvider(data);CGDataProviderRelease(data);}
    }
    ~EmbeddedFace(){if(font)CGFontRelease(font);}
};
inline NSFont* fontFor(float size,bool bold){
    static const EmbeddedFace face(embedded_fonts::sourceHanSans);
    if(face.font){
        CTFontRef native=CTFontCreateWithGraphicsFont(face.font,size,nullptr,nullptr);
        if(native && bold){
            if(auto heavier=CTFontCreateCopyWithSymbolicTraits(native,size,nullptr,kCTFontBoldTrait,kCTFontBoldTrait)){
                CFRelease(native);native=heavier;
            }
        }
        if(native)return CFBridgingRelease(native);
    }
    return bold?[NSFont boldSystemFontOfSize:size]:[NSFont systemFontOfSize:size];
}
struct Font {
    NSFont* native;
    Font(FontFamily*,float size,int style,int,std::wstring_view={})
        :native(fontFor(size,style==FontStyleBold)){}
};
constexpr NSLineBreakMode StringTrimmingEllipsisCharacter=NSLineBreakByTruncatingTail;
struct StringFormat {
    NSLineBreakMode trimming=NSLineBreakByClipping;
    void SetTrimming(NSLineBreakMode mode){trimming=mode;}
};
inline NSString* textString(const wchar_t* text,int length){
    const size_t count=length<0 ? wcslen(text) : size_t(length);
    return [[NSString alloc] initWithBytes:text length:count*sizeof(*text) encoding:NSUTF32LittleEndianStringEncoding];
}
inline NSDictionary* textAttributes(Font* font,SolidBrush* brush){
    const auto c=brush->color;
    return @{NSFontAttributeName:font->native,
             NSForegroundColorAttributeName:[NSColor colorWithSRGBRed:c.r green:c.g blue:c.b alpha:c.a]};
}
struct Graphics {
    CGContextRef ctx;
    explicit Graphics(CGContextRef c):ctx(c){}
    int Save(){CGContextSaveGState(ctx);return 0;}
    void Restore(int){CGContextRestoreGState(ctx);}
    void TranslateTransform(float x,float y){CGContextTranslateCTM(ctx,x,y);}
    void ScaleTransform(float x,float y){CGContextScaleCTM(ctx,x,y);}
    void RotateTransform(float a){CGContextRotateCTM(ctx,a*M_PI/180.);}
    void MultiplyTransform(Matrix* m){CGContextConcatCTM(ctx,m->t);}
    void SetSmoothingMode(int){CGContextSetShouldAntialias(ctx,true);}
    void SetPixelOffsetMode(int){} void SetTextRenderingHint(int){}
    void fill(Color c){CGContextSetRGBFillColor(ctx,c.r,c.g,c.b,c.a);}
    void stroke(Pen* p){auto c=p->color;CGContextSetRGBStrokeColor(ctx,c.r,c.g,c.b,c.a);
        CGContextSetLineWidth(ctx,p->width);CGContextSetLineCap(ctx,kCGLineCapRound);CGContextSetLineJoin(ctx,p->join);}
    void SetClip(GraphicsPath* p,int mode){
        CGContextBeginPath(ctx);
        if(mode==CombineModeExclude)CGContextAddRect(ctx,CGContextGetClipBoundingBox(ctx));
        CGContextAddPath(ctx,p->path);if(p->winding && mode!=CombineModeExclude)CGContextClip(ctx);else CGContextEOClip(ctx);
    }
    void SetClip(RectF bounds,int mode=CombineModeIntersect){
        GraphicsPath rect;
        CGPathAddRect(rect.path,nullptr,bounds);
        SetClip(&rect,mode);
    }
    void FillEllipse(SolidBrush* b,float x,float y,float w,float h){fill(b->color);CGContextFillEllipseInRect(ctx,CGRectMake(x,y,w,h));}
    void FillPath(SolidBrush* b,GraphicsPath* p){fill(b->color);CGContextAddPath(ctx,p->path);if(p->winding)CGContextFillPath(ctx);else CGContextEOFillPath(ctx);}
    void FillPath(LinearGradientBrush* b,GraphicsPath* p){
        Save();SetClip(p,CombineModeIntersect);auto cs=CGColorSpaceCreateDeviceRGB();
        auto grad=CGGradientCreateWithColorComponents(cs,b->rgba.data(),b->offsets.data(),4);
        CGContextDrawLinearGradient(ctx,grad,b->a,b->b,kCGGradientDrawsBeforeStartLocation|kCGGradientDrawsAfterEndLocation);
        CGGradientRelease(grad);CGColorSpaceRelease(cs);Restore(0);
    }
    void Clear(Color color){
        CGContextSaveGState(ctx);
        CGContextSetBlendMode(ctx,kCGBlendModeCopy);
        fill(color);
        CGContextFillRect(ctx,CGContextGetClipBoundingBox(ctx));
        CGContextRestoreGState(ctx);
    }
    void DrawRectangle(Pen* p,float x,float y,float w,float h){
        stroke(p);
        CGContextStrokeRect(ctx,CGRectMake(x,y,w,h));
    }
    void DrawPath(Pen* p,GraphicsPath* path){stroke(p);CGContextAddPath(ctx,path->path);CGContextStrokePath(ctx);}
    void DrawLine(Pen* p,float x,float y,float u,float v){GraphicsPath path;path.AddLine(x,y,u,v);DrawPath(p,&path);}
    void DrawBezier(Pen* p,PointF a,PointF b,PointF c,PointF d){GraphicsPath path;path.AddBezier(a,b,c,d);DrawPath(p,&path);}
    void DrawLines(Pen* p,const PointF* pts,int n){GraphicsPath path;path.AddLines(pts,n);DrawPath(p,&path);}
    void FillPolygon(SolidBrush* b,const PointF* pts,int n){GraphicsPath path;path.AddPolygon(pts,n);FillPath(b,&path);}
    void MeasureString(const wchar_t* text,int length,Font* font,PointF at,RectF* bounds){
        NSSize size=[textString(text,length) sizeWithAttributes:@{NSFontAttributeName:font->native}];
        *bounds=RectF(at.X,at.Y,float(size.width),float(size.height));
    }
    void DrawString(const wchar_t* text,int length,Font* font,PointF at,SolidBrush* brush){
        [textString(text,length) drawAtPoint:at withAttributes:textAttributes(font,brush)];
    }
    void DrawString(const wchar_t* text,int length,Font* font,RectF bounds,StringFormat* format,SolidBrush* brush){
        NSMutableParagraphStyle* paragraph=[NSMutableParagraphStyle new];
        paragraph.lineBreakMode=format->trimming;
        NSMutableDictionary* attributes=[textAttributes(font,brush) mutableCopy];
        attributes[NSParagraphStyleAttributeName]=paragraph;
        [textString(text,length) drawInRect:bounds withAttributes:attributes];
    }
};
}
