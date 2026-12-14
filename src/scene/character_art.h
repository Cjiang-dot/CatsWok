#pragma once
#include "art_primitives.h"
#include "layout.h"
#include "catmesh_art.h"
#include <cmath>

namespace art {
// Per-character artwork is imported in scene coordinates. Accessories use the original
// normalized head frame, and gameplay keeps its own eye line in core/head_projection.h.
struct HeadSurface : kitchen::HeadProjection<PointF> {
    using Projection=kitchen::HeadProjection<PointF>;
    const character::Skin& skin;
    float sx,syScale;
    explicit HeadSurface(const Motion& m,const character::Skin& s=character::active())
        :Projection(m),skin(s),sx(s.faceRadius.x/82.f),syScale(s.faceRadius.y/62.f){}
    PointF fit(PointF p)const{
        const auto o=skin.points[character::face];
        return {p.X+(o.x-faceX)+(p.X-faceX)*(sx-1),p.Y+(o.y-eyeY)+(p.Y-eyeY)*(syScale-1)};
    }
    float restY(float y)const{
        const float o=skin.points[character::face].y;
        return y+(eyeY-o)+(y-o)*(1.f/syScale-1);
    }
    PointF place(float x,float y)const{return fit(Projection::place(x,y));}
    PointF project(float x,float y,float z)const{return fit(Projection::project(x,y,z));}
    PointF surface(float x,float y)const{return fit(Projection::surface(x,y));}
    PointF artSurface(float x,float y)const{return surface((x-skin.points[character::face].x)/sx,restY(y));}
    PointF earRim(float x,float y,bool left)const{
        const float center=skin.points[character::face].x;
        const auto root=skin.points[left?character::earBaseL:character::earBaseR];
        const auto end=skin.points[left?character::earTipL:character::earTipR];
        const float base=restY(root.y),tip=restY(end.y);
        const float span=61.f*std::max(.15f,(base-tip)/(75.f-18.8f));
        // Measure sideways ear tilt in the local rest frame. The face roundness
        // stays independent of where an artist places either ear, and both ears
        // share one magnitude so neither side carries a different slope.
        const float sideways=(end.x-root.x)/sx+(left?13.f:-13.f);
        const float fromRoot=x-(faceX+(root.x-center)/sx);
        const float axis=sideways*fromRoot/std::max(16.f,std::abs(base-tip));
        return fit(Projection::rim(x,y,std::clamp((base+25.f-y+axis)/span,0.f,1.f)));
    }
    PointF rim(float x,float y)const{
        const float center=skin.points[character::face].x;
        const float divider=.5f*(skin.points[character::earBaseL].x+skin.points[character::earBaseR].x);
        return earRim(x,y,x<faceX+(divider-center)/sx);
    }
    float restX(float x)const{
        const float o=skin.points[character::face].x;
        return x+(faceX-o)+(x-o)*(1.f/sx-1);
    }
    PointF artRim(float x,float y)const{
        return rim(restX(x),restY(y));
    }
    void outline(GraphicsPath& path) const {
        svg_asset::appendPath(path,skin.paints[character::head]->layers[0],[this](float x,float y){return artRim(x,y);});
    }
};
template<class Map>
inline void skinPaint(Graphics& g,const svg_asset::Asset* art,Map map,bool alternate=false,float opacity=1,
                      unsigned ink=svg_asset::none){
    if(!art)return;
    for(std::size_t i=0;i<art->count;++i){
        auto layer=art->layers[i];layer.fill=layer.fillFor(alternate);layer.stroke=layer.strokeFor(alternate);
        if(ink!=svg_asset::none){
            if(layer.fill!=svg_asset::none)layer.fill=ink;
            if(layer.stroke!=svg_asset::none)layer.stroke=ink;
        }
        layer.fillOpacity*=opacity;layer.strokeOpacity*=opacity;
        if(layer.ellipse[2]>0){
            const auto& e=layer.ellipse;std::array<PointF,64> pts{};
            for(std::size_t j=0;j<pts.size();++j){float a=float(j)*6.2831853f/pts.size();pts[j]=map(e[0]+e[2]*std::cos(a),e[1]+e[3]*std::sin(a));}
            GraphicsPath path;path.AddPolygon(pts.data(),int(pts.size()));svg_asset::fillPath(g,path,layer);svg_asset::strokePath(g,path,layer);
        }else{
            GraphicsPath path;svg_asset::appendPath(path,layer,map);svg_asset::fillPath(g,path,layer);svg_asset::strokePath(g,path,layer);
        }
    }
}
inline void eye(Graphics& g,const HeadSurface& head,int side,bool paused,unsigned ink){
    using namespace character;
    const auto& skin=head.skin;const auto& p=head.pose;const bool left=side<0;
    const auto center=skin.points[left?eyeL:eyeR];const auto at=[&](float x,float y){return head.artSurface(x,y);};
    const float lid=paused?1.f:p.closure,hunt=std::clamp(p.hunt.value,0.f,1.f);
    if(head.heavy && !paused){skinPaint(g,skin.paints[left?effortL:effortR],at,false,1.f,ink);return;}
    if(lid>.94f){skinPaint(g,skin.paints[left?closedL:closedR],at,false,1.f,ink);return;}
    static const auto circle=[]{
        std::array<PointF,64> result{};
        for(std::size_t i=0;i<result.size();++i){const float a=float(i)*6.2831853f/result.size();result[i]={std::cos(a),std::sin(a)};}
        return result;
    }();
    const float localX=(center.x-skin.points[face].x)/head.sx,localY=head.restY(center.y);
    for(Part slot:{left?rimL:rimR,left?irisL:irisR,left?pupilL:pupilR}){
        const auto& l=skin.paints[slot]->layers[0];const auto& e=l.ellipse;
        const bool pupil=slot==pupilL||slot==pupilR;
        float px=(e[0]-center.x)/head.sx,py=(e[1]-center.y)/head.syScale;
        float rx=e[2]/head.sx,ry=e[3]/head.syScale;
        if(pupil){px+=p.eyesX.value*(3.4f-hunt);py+=p.eyesY.value*(2.6f-hunt);rx+=hunt*1.7f;ry+=hunt*1.7f;}
        std::array<PointF,64> points;
        for(std::size_t i=0;i<points.size();++i)points[i]=head.surface(localX+px+rx*circle[i].X,localY+(py+ry*circle[i].Y)*(1.f-lid*.94f));
        if(l.fill!=svg_asset::none){
            SolidBrush brush(rgb(l.fill,BYTE(255*l.fillOpacity)));g.FillPolygon(&brush,points.data(),int(points.size()));
        }
        if(l.stroke!=svg_asset::none){
            GraphicsPath outline;outline.AddPolygon(points.data(),int(points.size()));svg_asset::strokePath(g,outline,l);
        }
    }
}
inline PointF tailPoint(const character::Skin& skin,const kitchen::CatPose& p,float x,float y,bool all){
    const auto w=character::tailWeight(skin,{x,y},all);
    return {x+w.x*(std::sin(p.tailPhase)*(7.f+p.hunt.value*3.f)),y+w.y*(std::sin(p.tailPhase*1.3f)*(4.f+p.hunt.value*2.f))};
}
inline void seatedBody(GraphicsPath& path,const kitchen::CatPose& p,const character::Skin& skin=character::active()){
    svg_asset::appendPath(path,skin.paints[character::body]->layers[0],[&](float x,float y){return tailPoint(skin,p,x,y,false);});
}
inline void earHighlight(Graphics& g,const HeadSurface& head,float yaw,bool alternate){
    const bool left=head.sy>0;
    const auto attachment=head.skin.earHighlights[left?0:1].position(yaw);
    skinPaint(g,head.skin.paints[left?character::foldL:character::foldR],[&](float x,float y){
        return head.earRim(head.restX(attachment.x+x),head.restY(attachment.y+y),left);
    },alternate,(145.f/255)*std::abs(head.sy));
}

inline void cat(Graphics& g,bool orange,bool paused,const HeadSurface& head,GraphicsPath& facePath,
                const GraphicsPath* headClip,unsigned expressionInk){
    const auto& skin=head.skin;const auto& bodyLayer=skin.paints[character::body]->layers[0];
    const auto& headLayer=skin.paints[character::head]->layers[0];
    GraphicsPath bodyPath;seatedBody(bodyPath,head.pose,skin);
    auto coat=[&](GraphicsPath& path,const svg_asset::Layer& l){auto p=l;p.fill=l.fillFor(orange);svg_asset::fillPath(g,path,p);};
    coat(bodyPath,bodyLayer);svg_asset::strokePath(g,bodyPath,bodyLayer,orange);
    skinPaint(g,skin.paints[character::tailDetail],[&](float x,float y){return tailPoint(skin,head.pose,x,y,true);},orange);
    skinPaint(g,skin.paints[character::bodyDetail],svg_asset::LocalPoint{},orange);
    if(orange)skinPaint(g,skin.paints[character::bib],svg_asset::LocalPoint{},true);
    ScopedGraphicsState hood(g);
    if(headClip)g.SetClip(headClip,CombineModeIntersect);
    coat(facePath,headLayer);
    {
        ScopedGraphicsState silhouette(g);
        g.SetClip(&bodyPath,CombineModeExclude);
        svg_asset::strokePath(g,facePath,headLayer,orange);
    }
    ScopedGraphicsState features(g);
    g.SetClip(&facePath,CombineModeIntersect);
    const auto rim=[&](float x,float y){return head.artRim(x,y);};
    skinPaint(g,skin.paints[character::headDetail],rim,orange);
    earHighlight(g,head,head.pose.yaw.value,orange);
    for(int side:{-1,1}){
        eye(g,head,side,paused,expressionInk);
        const auto ink=head.heavy&&!paused?expressionInk:svg_asset::none;
        skinPaint(g,skin.paints[side<0?character::whiskersL:character::whiskersR],
                  [&](float x,float y){return head.artSurface(x,y);},orange,1.f,ink);
    }
}


inline void pumpkin(Graphics& g,const HeadSurface& h,const svg_asset::Asset* asset){
    ScopedGraphicsState seated(g);
    g.TranslateTransform(-8*h.sr,8*h.cr);
    // The silhouette is round in plan; its sewn ribs turn with the head.
    auto dome=[&](float a,float lat){
        float r=std::cos(lat);
        return h.project(73*r*std::sin(a),73-48*std::sin(lat),49*r*std::cos(a));
    };
    constexpr float depth[][3]={{0,0,0},{3,0,0},{1,1,0},{0,2,0},{45,45,0}};
    GraphicsPath cap;
    svg_asset::appendPath(cap,asset->layers[0],[&](float x,float y,std::size_t c,std::size_t v){
        const float z=depth[c][v];
        return h.project(x*h.cy-z*h.sy,y,x*h.sy+z*h.cy);
    });
    svg_asset::fillPath(g,cap,asset->layers[0]);
    {
        ScopedGraphicsState clipped(g);
        g.SetClip(&cap,CombineModeIntersect);
        for(int i=-1;i<=1;++i){
            float a=i*.83f;
            float facing=std::clamp(std::cos(a+h.yaw)*3.f,0.f,1.f);
            std::array<PointF,23> rib{};
            for(size_t j=0;j<rib.size();++j)
                rib[j]=dome(a,1.39f-1.58f*j/(rib.size()-1));
            Pen seam(rgb(0xC77B46,BYTE(255*facing)),2.6f);g.DrawLines(&seam,rib.data(),int(rib.size()));
        }
    }
    svg_asset::strokePath(g,cap,asset->layers[0]);
    for(std::size_t i=1;i<asset->count;++i){
        GraphicsPath stem;
        svg_asset::appendPath(stem,asset->layers[i],[&](float x,float y,std::size_t c,std::size_t){
            auto p=h.project(x,y,c==0?2.f:-3.f);
            return i==2?PointF(p.X-1,p.Y-(c==0?1.f:0.f)):p;
        });
        svg_asset::strokePath(g,stem,asset->layers[i]);
    }
}

inline void fishBack(Graphics& g,const HeadSurface& h,const svg_asset::Asset* asset){
    constexpr float tail[][3]={{-13,0,0},{-15,-20,-22},{-25,-19,-17},{-15,-19,-19},{-15,-10,-10}};
    constexpr float seam[][3]={{-9,0,0},{-12,-16,-19}};
    constexpr float body[][3]={{3,0,0},{6,-5,-7},{-12,-12,-10},{-8,-5,-2},{22,21,13},{14,6,3}};
    const float sway=std::clamp(-h.pose.yaw.velocity*2.4f+h.pose.pitch.velocity,-9.f,9.f);
    svg_asset::renderProjected(g,*asset,[&](std::size_t layer,std::size_t c,std::size_t v,float x,float y){
        if((layer==0 && ((c==1 && v>0) || c==2 || c==3 || (c==4 && v==0))) ||
           (layer==1 && c==1 && v>0))y+=sway;
        return h.project(x,y,layer==0?tail[std::min<size_t>(c,4)][v]:(layer==1?seam[c][v]:body[std::min<size_t>(c,5)][v]));
    });
}

// Round stuffed snout. Its eye and gill sit on the curved surface, including
// when the head turns far enough for the cat's nearer ear to hide the snout.
inline void fishSnout(Graphics& g,const HeadSurface& h,bool front,const svg_asset::Asset* asset){
    const auto* layers=asset->layers;
    const float radius=layers[0].ellipse[2],ry=layers[0].ellipse[3];
    const float cx=layers[0].ellipse[0],cy=layers[0].ellipse[1];
    auto center=h.project(cx,cy,18);
    const float noseX=radius*h.sx,noseY=ry*h.syScale,inkY=radius*h.syScale;
    float depth=18*h.cy+84*h.sy;
    if(front && depth<=-radius)return;
    ScopedGraphicsState state(g);
    if(front && depth<0){
        float visible=std::sqrt(std::max(0.f,1-depth*depth/(radius*radius)));
        GraphicsPath nearCap;nearCap.AddArc(center.X-noseX*visible,center.Y-inkY*visible,
                                           2*noseX*visible,2*inkY*visible,0,360);nearCap.CloseFigure();
        g.SetClip(&nearCap,CombineModeIntersect);
    }
    oval(g,layers[0].fill,center.X-noseX,center.Y-noseY,2*noseX,2*noseY);
    // Carry the outer ink around the nose only; the cheek flows into the hood.
    // The round piping follows the stuffed muzzle radius around the shorter oval face patch.
    GraphicsPath nose;nose.AddArc(center.X-noseX,center.Y-inkY,2*noseX,2*inkY,83.f,192.f);
    Pen noseInk(rgb(furOutline),2.3f);g.DrawPath(&noseInk,&nose);
    auto patch=[&](float angle,float y,float offset){
        float r=std::sqrt(std::max(0.f,1-y*y/(ry*ry)))*(radius+offset);
        return h.project(cx+r*std::sin(angle),cy+y,18+r*std::cos(angle));
    };
    // A painted disk foreshortens with its local surface normal.
    auto disk=[&](const svg_asset::Layer& layer,float inset){
        std::array<PointF,36> ring{};
        for(size_t i=0;i<ring.size();++i){
            float t=i*6.2831853f/ring.size();
            ring[i]=patch(layer.ellipse[0]+layer.ellipse[2]*std::cos(t),layer.ellipse[1]+layer.ellipse[3]*std::sin(t),inset);
        }
        SolidBrush fill(rgb(layer.fill));g.FillPolygon(&fill,ring.data(),int(ring.size()));
    };
    disk(layers[1],.3f);disk(layers[2],.5f);disk(layers[3],.75f);
    svg_asset::renderProjected(g,{asset->name,layers+4,1},[&](std::size_t,std::size_t,std::size_t,float a,float y){
        return patch(a,y,0);
    });
}

inline void fishBand(Graphics& g,const HeadSurface& h,bool front,const svg_asset::Asset* asset){
    const auto* layers=asset->layers;
    // Sweep the padded brow around an elliptical cross-section. The tangent
    // longitudes move as the skull turns; stitched scales stay on the fabric.
    auto fabric=[&](float a,float height,float padding){
        float c=std::cos(a);
        return h.project((85+padding)*std::sin(a),73-20*c+height,(64+padding)*c);
    };
    // On the far side, the ear covers the end of the band as it goes behind the skull.
    float tangent=std::atan2(85*h.cy,64*h.sy);
    float first=std::max(-1.93f,tangent-3.14159265f),last=std::min(1.86f,tangent);
    if(front){
        float phase=std::atan2(85*h.sy,64*h.cy);
        float limit=std::acos(12.f/std::hypot(85*h.sy,64*h.cy));
        first=std::max(first,-limit-phase);last=std::min(last,limit-phase);
    }
    constexpr int samples=47;
    std::array<PointF,2*samples> outline{};
    std::array<PointF,samples> hem{};
    for(int i=0;i<samples;++i){
        float a=first+(last-first)*i/(samples-1);
        float c=std::cos(a),taper=1-.56f*std::clamp((a-1.12f)/.66f,0.f,1.f);
        outline[i]=fabric(a,(-10-3*c)*taper,-4*taper);
        hem[i]=fabric(a,(9+3*c)*taper,5*taper);
        outline[2*samples-1-i]=hem[i];
    }
    GraphicsPath band;band.AddPolygon(outline.data(),int(outline.size()));
    svg_asset::fillPath(g,band,layers[0]);
    Pen piping(rgb(layers[1].stroke),layers[1].width);g.DrawLines(&piping,outline.data(),samples);
    Pen hemThread(rgb(layers[2].stroke),layers[2].width);g.DrawLines(&hemThread,hem.data(),samples);
    ScopedGraphicsState state(g);
    g.SetClip(&band,CombineModeIntersect);
    for(int i=-3;i<=3;++i){
        float a=i*.30f;
        if(a<first || a>last)continue;
        svg_asset::renderProjected(g,{asset->name,layers+3,1},[&](std::size_t,std::size_t,std::size_t,float u,float y){
            return fabric(a+u,y,3);
        });
    }
}

struct ConeRings {
    static constexpr int count=64;
    std::array<PointF,count> lip{},neck{};
    explicit ConeRings(const HeadSurface& h,const svg_asset::Asset* coneAsset){
        // Use the same cheek tangent, jaw extension, and head roll as the face.
        float width=std::hypot(h.cy,72.f/82.f*h.sy);
        float jaw=22.f*std::max(0.f,h.sp);
        for(int i=0;i<count;++i){
            float a=i*6.2831853f/count,c=std::cos(a),s=std::sin(a);
            const auto& top=coneAsset->layers[0].ellipse;const auto& bottom=coneAsset->layers[1].ellipse;
            lip[i]=h.place(top[2]*width*c+5*h.sy,top[1]-eyeY+top[3]*s+jaw+4*h.sp*s-4*h.sy*c);
            neck[i]=h.place(bottom[2]*width*c-4*h.sy,bottom[1]-eyeY+bottom[3]*s+jaw-2*h.sy*c);
        }
    }
};

inline void coneWall(Graphics& g,const ConeRings& rings,bool front,const svg_asset::Asset* coneAsset){
    constexpr int count=ConeRings::count;
    const auto& lip=rings.lip;const auto& neck=rings.neck;
    std::array<bool,count> isFront{};
    for(int i=0;i<count;++i){
        isFront[i]=lip[(i+1)%count].X<lip[i].X;
    }
    // Fill a whole continuous arc in one pass so the translucent shell has no seams.
    for(int i=0;i<count;++i){
        bool nearArc=isFront[i];
        if(isFront[(i+count-1)%count]==nearArc || (front && !nearArc))continue;
        std::array<PointF,count+1> outer{},inner{};
        int n=0,j=i;
        do{
            outer[n]=lip[j];inner[n]=neck[j];++n;j=(j+1)%count;
        }while(j!=i && isFront[j]==nearArc);
        outer[n]=lip[j];inner[n]=neck[j];++n;
        GraphicsPath wall;wall.AddLines(outer.data(),n);
        std::reverse(inner.begin(),inner.begin()+n);wall.AddLines(inner.data(),n);wall.CloseFigure();
        GraphicsPath opening;opening.AddPolygon(lip.data(),count);
        {
            ScopedGraphicsState shell(g);
            if(front)g.SetClip(&opening,CombineModeExclude);
            const auto& plastic=coneAsset->layers[front?1:0];
            if(!front && nearArc)g.SetClip(&opening,CombineModeIntersect);
            svg_asset::fillPath(g,wall,plastic);
            if(!front && nearArc)continue;
            Pen binding(rgb(coneAsset->layers[4].stroke),coneAsset->layers[4].width);g.DrawLines(&binding,inner.data(),n);
            if(front){
                // Two pearl snaps on the overlapping strip of plastic.
                int k=n/3;
                auto a=outer[k],b=inner[n-1-k];
                for(float t:{.35f,.67f}){
                    float x=a.X+(b.X-a.X)*t,y=a.Y+(b.Y-a.Y)*t;
                    ScopedGraphicsState snap(g);
                    g.TranslateTransform(x,y);
                    svg_asset::render(g,{coneAsset->name,coneAsset->layers+2,2});
                }
            }
        }
        const auto& trimStyle=coneAsset->layers[front?6:5];
        Pen trim(rgb(trimStyle.stroke),trimStyle.width);
        trim.SetStartCap(LineCapRound);trim.SetEndCap(LineCapRound);
        g.DrawLines(&trim,outer.data(),n);
    }
}


// Returns the mesh hood so the caller can hand the arms its footprint: they grip the wok in
// front of the body and are drawn after the hood, so they have to stay out of it. `bodyOut`
// takes the wearer's own drawing, so the caller can lay the shapes the body keeps in front of
// the hat back on top once the hood's near layer is painted.
inline std::unique_ptr<MeshDrawing> dressedCat(Graphics& g,const plugins::Entry& body,const plugins::Entry* hat,bool paused,const HeadSurface& h,GraphicsPath& face,const catmesh::Motion& bodyMotion={},const catmesh::Motion& hatMotion={},bool hoodFrontLater=false,std::unique_ptr<MeshDrawing>* bodyOut=nullptr){
    using plugins::Style;
    // Mesh cats read the stiffer follow pair so the head starts turning sooner and
    // settles with a small overshoot. The vector cat keeps the original springs.
    const catmesh::V angle{h.pose.fastYaw.value,h.pose.fastPitch.value};
    // The view samples already carry the yaw and pitch; the rest of the head springs
    // ride on top so a mesh cat nods, leans and squashes like the vector one.
    catmesh::Pose pose;
    pose.cosRoll=h.cr;pose.sinRoll=h.sr;
    pose.dx=h.dx-h.pose.yaw.value*5.f;
    pose.dy=h.dy-h.pose.pitch.value*4.8f;
    pose.squash=h.pose.squash.value*.12f;
    {
        const float hunt=std::clamp(h.pose.hunt.value,0.f,1.f);
        // Pass the gaze itself. The runtime turns it into a share of the room the pupil
        // has left inside the iris, so a foreshortened eye still presses to one side.
        pose.eyeAimX=h.pose.eyesX.value;
        pose.eyeAimY=h.pose.eyesY.value;
        pose.eyeGrow=hunt*2.4f;
        pose.eyeClose=paused?1.f:std::clamp(h.pose.closure,0.f,1.f);
    }
    std::unique_ptr<MeshDrawing> hood;
    if(hat&&hat->mesh){
        // Whatever face the hat carries looks along the same share of the aim as the cat's
        // pupils, so it follows the pointer instead of staring past it. The meshes store the
        // eyes at rest; this slide is the whole animation.
        const catmesh::V gaze={h.pose.eyesX.value*3.2f,h.pose.eyesY.value*3.2f};
        hood=std::make_unique<MeshDrawing>(*hat->mesh,angle,hatMotion,false,pose,hat->gazeParts,gaze);
    }
    auto accessory=[&](bool front){
        if(!hat)return;
        auto asset=hat->art.svg.get();
        if(hood){
            if(front)hood->drawFront(g,hat->frontBacking);
            else hood->draw(g,catmesh::Pass::behind);
            return;
        }
        switch(hat->style){
        case Style::cone:coneWall(g,ConeRings(h,asset),front,asset);break;
        case Style::fish:
            if(!front)fishBack(g,h,hat->back.svg.get());
            fishBand(g,h,front,hat->detail.svg.get());fishSnout(g,h,front,asset);break;
        case Style::pumpkin:if(front)pumpkin(g,h,asset);break;
        case Style::plain:{
            ScopedGraphicsState state(g);
            auto origin=h.project(0,eyeY,0);g.TranslateTransform(origin.X,origin.Y);
            g.RotateTransform(std::atan2(h.sr,h.cr)*57.29578f);
            image(g,front?hat->art:hat->back,255,200);break;
        }
        case Style::santa: {
            if (!front)
                break;
            if (asset->count != 6) {
                svg_asset::renderProjected(g, *asset,
                                           [&](std::size_t, std::size_t, std::size_t, float x, float y) {
                                               return h.project(x, y, 22.f);
                                           });
                break;
            }
            // Six layers: cone fill, cone stroke, fur band, pompom, droop fill, droop stroke.
            // The droop and the pompom turn with the chain; the cone and the band ride the
            // head. Every vertex takes its depth from one of two fields, so the layers that
            // share a point stay on the same plane and the tail cannot leave the tip.
            auto place = [&](std::size_t layer, float x, float y) {
                catmesh::V at{x, y};
                if (layer >= 3)
                    at = santa::apply(at, hatMotion);
                const double z = layer == 2 ? santa::brimDepth(at.x, at.y) : santa::bodyZ;
                return h.project(float(at.x), float(at.y), float(z));
            };
            auto paint = [&](std::size_t layer, const GraphicsPath *clip) {
                ScopedGraphicsState state(g);
                if (clip)
                    g.SetClip(clip, CombineModeIntersect);
                const auto &layerArt = asset->layers[layer];
                GraphicsPath path;
                svg_asset::appendPath(path, layerArt, [&](float x, float y, std::size_t, std::size_t) {
                    return place(layer, x, y);
                });
                svg_asset::fillPath(g, path, layerArt);
                svg_asset::strokePath(g, path, layerArt);
            };
            // The band is a ring, so half of it wraps behind the cone once the head turns. The
            // whole band goes down first and the cone paints over the far half; the near half
            // is laid back on top afterwards, cut on the line where the band's own depth runs
            // out, which is a no-op while the cat looks straight ahead.
            GraphicsPath nearHalf;
            const double split = santa::brimSplit(h.cy, h.sy);
            const float splitX = float(std::min(std::abs(split), 48.) * (split < 0 ? -1. : 1.));
            // The cut has to ride the band's own surface: its depth leans with y, so a line
            // projected at one constant depth drifts off the equal-depth contour by a few
            // pixels at the band's two rims and leaves a notch where the tail crosses it.
            const float topY = 30.f, bottomY = 88.f;
            const auto top = h.project(splitX, topY, float(santa::brimDepth(splitX, topY)));
            const auto bottom = h.project(splitX, bottomY, float(santa::brimDepth(splitX, bottomY)));
            const float dx = bottom.X - top.X, dy = bottom.Y - top.Y;
            const float length = std::hypot(dx, dy);
            // Which side of that line is the far half; the head's own turn fixes the sign.
            const float side = h.sy < 0 ? -1.f : 1.f;
            const float nx = length > 1e-6f ? dy / length * side : side;
            const float ny = length > 1e-6f ? -dx / length * side : 0.f;
            const float reach = 600.f;
            const PointF nearSide[4] = {{top.X, top.Y}, {bottom.X, bottom.Y},
                                        {bottom.X - nx * reach, bottom.Y - ny * reach},
                                        {top.X - nx * reach, top.Y - ny * reach}};
            nearHalf.AddPolygon(nearSide, 4);
            // The band goes down whole, so no part of it can go missing where the cone ends;
            // the cone then paints over the half that has wrapped behind it, and the near half
            // is laid back on top. While the cat looks ahead the near half is the whole band,
            // and the drawn front view comes through untouched.
            paint(2, nullptr);
            paint(0, nullptr);
            paint(1, nullptr);
            paint(2, &nearHalf);
            for (std::size_t layer = 3; layer < asset->count; ++layer)
                paint(layer, nullptr);
            break;
        }
        default:if(front)svg_asset::renderProjected(g,*asset,[&](std::size_t layer,std::size_t,std::size_t,float x,float y){
            const float depth=hat->style==Style::chili&&layer==1?25.f:hat->style==Style::crab&&layer+1==asset->count?27.f:22.f;
            return h.project(x,y,depth);
        });
        }
    };
    accessory(false);
    // The hood follows the wearer's head. Keep the ears inside its outline while the
    // shoulders, forelegs and tail can extend freely past the hem.
    GraphicsPath hoodShape;
    const bool coversEars = hood && hood->hasPart(hat->earMask);
    if (coversEars)
        hood->silhouette(hoodShape);
    const auto* headClip = coversEars ? &hoodShape : nullptr;
    if (body.mesh) {
        const float effort=h.heavy && !paused?(h.straining?4.8f:4.f):0.f;
        const CatExpression expression{body.expressionInk,effort,effort==0.f&&pose.eyeClose>.94,&body.whiskerParts};
        if(effort>0||expression.closed)pose.eyeClose=pose.eyeGrow=pose.eyeAimX=pose.eyeAimY=0;
        MeshDrawing::VertexWarp ears;
        HeadSurface earHead=h;
        std::vector<int> earParts=body.earOutlineParts;
        earParts.insert(earParts.end(),body.earSwayParts.begin(),body.earSwayParts.end());
        std::vector<int> warpParts=earParts;
        // Parts the manifest names as ear are ear. The sideways gate exists to keep the
        // forehead and the cheeks out of a head-sized outline, but reading that off position
        // alone shut the widest row of the siamese inner ear out of its own hinge: its outer
        // edge sits further from the ear axis than any outline point the gate was tuned on.
        // A named part keeps the root-to-tip fade and drops the sideways test.
        std::vector<char> namedEar(body.mesh->parts.size(),0);
        for(int part:body.earSwayParts)
            if(part>=0&&part<int(namedEar.size()))namedEar[part]=1;
        // Antennae are standalone shapes, so they do not need the ear's cheek gate. Measure
        // each named part in rest space, split the pair at the face line, and hinge about the
        // base of its own stalk rather than a hard-coded coordinate.
        struct AntennaHinge {int part;float centerX,rootY,span;bool left;};
        std::vector<AntennaHinge> antennae;
        for(int part:body.antennaSwayParts){
            if(part<0||part>=int(body.mesh->parts.size()))continue;
            warpParts.push_back(part);
            float l=INFINITY,t=INFINITY,r=-INFINITY,b=-INFINITY;
            for(const auto& path:body.mesh->parts[part].paths)
                for(const auto& pt:path.points){
                    l=std::min(l,float(pt.x));r=std::max(r,float(pt.x));
                    t=std::min(t,float(pt.y));b=std::max(b,float(pt.y));
                }
            const float center=angle.x>1e-6?2*faceX-(l+r)*.5f:(l+r)*.5f;
            if(l<=r&&t<=b)antennae.push_back({part,center,b,std::max(12.f,b-t),center<faceX});
        }
        if(!earParts.empty()){
            const bool follow=!body.earOutlineParts.empty();
            // Use the mesh's live view springs so the ear tips follow the same turn as the face.
            earHead.yaw=float(angle.x)*.64f;
            earHead.cy=std::cos(earHead.yaw);earHead.sy=std::sin(earHead.yaw);
            earHead.cp=std::cos(float(angle.y)*.38f);earHead.sp=std::sin(float(angle.y)*.38f);
            earHead.dx=float(pose.dx+angle.x*5.);
            earHead.dy=float(pose.dy+angle.y*4.8);
            ears=[&](int part,catmesh::V rest,catmesh::V posed){
                // Match the sampled outline before choosing the hinge and the ear axis.
                if(angle.x>1e-6)rest.x=2*faceX-rest.x;
                // Fade along the ear itself instead of a fixed horizontal band. The seam sits
                // just below the ear root, where the mesh cheek and the projected cheek already
                // agree, so the two sources meet without the outline changing direction.
                const auto& sk=earHead.skin;
                const float center=sk.points[character::face].x;
                const float divider=faceX+(.5f*(sk.points[character::earBaseL].x+
                                               sk.points[character::earBaseR].x)-center)/earHead.sx;
                const bool left=float(rest.x)<divider;
                const auto root=sk.points[left?character::earBaseL:character::earBaseR];
                const auto end=sk.points[left?character::earTipL:character::earTipR];
                const float base=earHead.restY(root.y),tip=earHead.restY(end.y);
                const float span=std::max(24.f,std::abs(base-tip));
                // Two weights, on purpose. The rig follow has to fade in over a wide band or
                // its seam shows. The sway must not: it is one hinge, so it starts at zero on
                // the root itself and reaches full within a short step above it - a wide band
                // would turn the ear 40% at the root and 100% at the tip, which reads as the
                // ear being stretched rather than tipped.
                const float seam=base+span*.28f;
                float weight=std::clamp((seam-float(rest.y))/(seam-(base-span*.36f)),0.f,1.f);
                weight=weight*weight*(3.f-2.f*weight);
                // The sway cannot be gated by height alone. An ear shares its part with the whole
                // head outline, so the forehead between the ears and the back of the skull sit at
                // the very same rows: a row test rotated the entire crown, and because the crown
                // is split down the middle it also turned half of it each way, which tore the
                // skull's stroke. Gate it on the ear's own axis instead. Along the root-to-tip
                // line the forehead only reaches a tenth of the way - it is far to the side of
                // both ears - while every point of the ear itself is past a third. Sideways, the
                // widest point of an ear is about two thirds of the ear's height from its axis.
                const float rootX=earHead.restX(root.x),rootY=earHead.restY(root.y);
                const float tipX=earHead.restX(end.x),tipY=earHead.restY(end.y);
                const float dx=tipX-rootX,dy=tipY-rootY;
                const float length=std::max(1.f,std::sqrt(dx*dx+dy*dy));
                const float ux=dx/length,uy=dy/length;
                const float rx=float(rest.x)-rootX,ry=float(rest.y)-rootY;
                const float along=(rx*ux+ry*uy)/length;
                const float across=std::abs(rx*uy-ry*ux);
                const float half=span*.62f;
                const float outside=std::clamp((across-half*.95f)/(half*.35f),0.f,1.f);
                const float inside=1.f-outside*outside*(3.f-2.f*outside);
                // A ribbon leaves its root where it is by construction, so `lift` no longer has
                // to fade the angle in across the whole ear the way a rigid turn needed. Its one
                // remaining job is to say where the ear ends and the skull begins: reach one just
                // above the seam and stay there. A wide fade would hand every row a different
                // share of the bend, and the row where that share climbs fastest is the row that
                // creases.
                float lift=std::clamp((along-.10f)/.16f,0.f,1.f);
                lift=lift*lift*(3.f-2.f*lift);
                const float hinge=(namedEar[size_t(part)]?1.f:inside)*lift;
                // Nothing on the cheek is ever named: both weights are exactly zero below the
                // ear root, so the face is drawn where the mesh put it, with no spring, no
                // bone and no blend to undo.
                // Overlapping antenna and ear vertices must keep their own hinges.
                for(const auto& a:antennae){
                    if(part!=a.part)continue;
                    const float along=(a.rootY-float(rest.y))/a.span;
                    if(along<=0.f)return PointF(float(posed.x),float(posed.y));
                    float lift=std::clamp(along,0.f,1.f);
                    lift=lift*lift*(3.f-2.f*lift);
                    // The stalks take the same feed kick, live and undamped by the hinge, plus
                    // the head trail; only the slow drift is mirrored.
                    const float spring=h.pose.ear.value*.9f+h.pose.earSway.value*.55f;
                    const float drift=std::sin(float(earHead.now)*.61f+(a.left?1.9f:4.1f))*.018f;
                    const float swing=std::clamp(spring+drift*(a.left?1.f:-1.f),-.14f,.14f)*lift;
                    const auto pivot=earHead.place(a.centerX-faceX,earHead.restY(a.rootY)-eyeY);
                    const float ax=float(posed.x)-pivot.X,ay=float(posed.y)-pivot.Y;
                    const float c=std::cos(swing),s=std::sin(swing);
                    return PointF(pivot.X+ax*c-ay*s,pivot.Y+ax*s+ay*c);
                }
                if(weight==0.f&&hinge==0.f)return PointF(float(posed.x),float(posed.y));
                PointF mixed{float(posed.x),float(posed.y)};
                if(follow && weight>0.f){
                    const auto projected=earHead.artRim(float(rest.x),float(rest.y));
                    mixed={mixed.X+(projected.X-mixed.X)*weight,mixed.Y+(projected.Y-mixed.Y)*weight};
                }
                if(hinge==0.f)return mixed;
                // One hinge at the ear root, two inputs. The feed kick is what the ears are for:
                // both tips bend outwards together (mirrored, so the pair opens instead of the
                // whole head leaning) and the spring brings them back with a couple of shrinking
                // bounces. The head trail is added on top, same direction for both, small enough
                // to read as weight rather than as being pulled on a string.
                // Two segments on one root hinge. The base of the ear turns with the head; the
                // tip is a second, softer segment that arrives a few frames late. `lag` is only
                // the difference between them, so a steady turn still draws one clean arc and
                // only the start and the stop of a turn open the ear into a slight S - the
                // layered delay is what a single hinge could never have. Both segments share a
                // direction (the pair leans one way together, the way ears on one skull do);
                // only the breath is mirrored, since it opens the pair outwards.
                constexpr float idle=.014f;
                const float turnBase=std::clamp(h.pose.earSway.value,-.15f,.15f);
                const float lag=std::clamp(h.pose.earTip.value-turnBase,-.05f,.05f);
                const float breath=std::sin(float(earHead.now)*.73f+(left?.9f:2.6f))*idle*(left?1.f:-1.f);
                // The idle scratch is the only thing left on `ear`, and it stays tiny: a cat
                // flicking one ear while it dozes, not a fourth input to the head physics.
                const float scratch=std::clamp(h.pose.ear.value,-.12f,.12f)*.5f*(left?1.f:-1.f);
                // The tip's delay rides the top of the ear only. Spread over the whole length it
                // reached into the middle of the curve and the ear read as bent twice; kept above
                // the halfway point it reads as the tip still arriving after the base has
                // stopped - which is the whole of the delay.
                float late=std::clamp((along-.42f)/.50f,0.f,1.f);
                late=late*late*(3.f-2.f*late);
                // A bend, not a slide and not a fan. Turning every vertex about the same root by
                // its own share of one angle is a fan: neighbouring rows land at different angles,
                // so the strip is stretched along its length and sheared across it, and the row
                // where the share climbs fastest reads as a crease. A strip that actually bends
                // keeps its spine length and keeps every cross-section square to the spine. `phi`
                // is how far the strip has turned at a fraction of the way from root to tip; the
                // spine is the integral of its tangent, and a point at signed sideways offset
                // rides the normal there. No stretch, no shear, no crease - a leaf, not a hinge.
                // The gain makes up for what the arc takes away: a fan moves the tip by the full
                // angle times the ear length, a bend by about half of it, and the ears have to
                // travel the same eight pixels either way.
                constexpr float gain=1.3f;
                const float bend=std::clamp(turnBase+breath+scratch+lag*late,-.18f,.18f)*gain;
                const float sideways=rx*uy-ry*ux;
                const auto phi=[&](float u){
                    const float k=std::clamp(u,0.f,1.f);
                    return bend*(k*k*(3.f-2.f*k));
                };
                constexpr int segments=4;
                float cx=0.f,cy=0.f;
                for(int i=0;i<segments;++i){
                    const float u0=along*float(i)/segments,u1=along*float(i+1)/segments;
                    const float mid=phi((u0+u1)*.5f);
                    cx+=std::cos(mid)*(u1-u0);
                    cy+=std::sin(mid)*(u1-u0);
                }
                const float turnEnd=phi(along);
                const float localX=(cx-along)*length-sideways*std::sin(turnEnd);
                const float localY=cy*length+sideways*(std::cos(turnEnd)-1.f);
                // The travel is taken in rest space, from the point's own offset to the ear axis,
                // and only the resulting delta is added to the drawn point: projecting a moving
                // pivot was what used to translate the whole ear and push the tip out of the
                // frame. The cap is a safety net for a hand shaking the pointer, not the working
                // range.
                return PointF(mixed.X+(localX*ux-localY*uy)*hinge,mixed.Y+(localX*uy+localY*ux)*hinge);
            };
        }
        auto worn = std::make_unique<MeshDrawing>(*body.mesh, angle, bodyMotion, !body.meshArms, pose,
                                                  std::vector<int>{},catmesh::V{},expression,warpParts,ears,
                                                  // No smoothing pass: it rebuilds the whole outline as
                                                  // one spline, so moving the ear would nudge the cheek
                                                  // by a pixel even where the weight is zero. The mesh
                                                  // draws polylines everywhere else anyway.
                                                  false);
        worn->draw(g, catmesh::Pass::front, 0, INT_MAX, headClip);
        if(!body.earOutlineParts.empty() && std::abs(earHead.sy)>.001f){
            ScopedGraphicsState inside(g);
            if(headClip)g.SetClip(headClip,CombineModeIntersect);
            if(worn->clipToPart(g,body.earOutlineParts.front()))
                earHighlight(g,earHead,float(angle.x),false);
        }
        if (bodyOut)
            *bodyOut = std::move(worn);
    } else
        cat(g,body.alternate,paused,h,face,headClip,body.expressionInk);
    // A mesh hood's near layer can wait: the scene paints the forelegs whole and then lays
    // this layer over them, so the hem keeps a clean edge instead of clipping the arms into
    // stair steps. Everything else keeps the usual order.
    if (!(hoodFrontLater && hood)) {
        accessory(true);
        // Where the caller is not going to lay the near layer itself, the shapes the body
        // keeps in front of its hat go back on top here, so a preview matches the scene.
        if (hood && bodyOut && *bodyOut)
            for (int part : body.overHat)
                (*bodyOut)->drawPart(g, part);
    }
    return std::move(hood);
}

// An arm bends at one elbow and reaches straight for its grip.
inline void paw(Graphics& g, PointF grip, PointF shoulder, int side, const plugins::Entry& body,
                const character::Skin& skin) {
    if(body.meshArms)return;
    const bool orange=body.alternate;
    const auto& material=skin.paints[side<0?character::armFillL:character::armFillR]->layers[0];
    const auto* outlineArt=skin.paints[side<0?character::armInkL:character::armInkR];
    const auto* wristArt=skin.paints[side<0?character::wristL:character::wristR];
    const float dx=grip.X-shoulder.X,dy=grip.Y-shoulder.Y;
    const float distance=std::hypot(dx,dy);
    float slack=std::clamp((82.f-distance)/50.f,0.f,1.f);
    slack=slack*slack*(3.f-2.f*slack);
    const float bend=slack*std::min(24.f,distance*.42f)/std::max(1.f,distance);
    const PointF elbow{shoulder.X+dx*.53f+dy*bend,shoulder.Y+dy*.53f-dx*bend+3.f};

    // Bind the SVG's x=0 shoulder and x=60 grip to the moving arm.
    // Control handles beyond either joint follow its tangent to round the caps.
    auto pose=[&](float x,float y){
        const float t=std::clamp(x/character::armSpan,0.f,1.f),u=1.f-t;
        PointF center,tangent;
        center={u*u*shoulder.X+2*u*t*elbow.X+t*t*grip.X,
                u*u*shoulder.Y+2*u*t*elbow.Y+t*t*grip.Y};
        const float tx=u*(elbow.X-shoulder.X)+t*(grip.X-elbow.X);
        const float ty=u*(elbow.Y-shoulder.Y)+t*(grip.Y-elbow.Y);
        const float norm=std::max(.01f,std::hypot(tx,ty));
        tangent={tx/norm,ty/norm};
        const float beyond=x-std::clamp(x,0.f,character::armSpan);
        const PointF surface{center.X-tangent.Y*y,center.Y+tangent.X*y};
        return surface+PointF(tangent.X*beyond,tangent.Y*beyond);
    };
    GraphicsPath coat;
    svg_asset::appendPath(coat,material,pose);

    // Blend the moving shoulder into its body over nine drawing units.
    const float invLength=1.f/std::max(1.f,distance);
    PointF padding{20.f*dx*invLength,20.f*dy*invLength};
    const unsigned color=body.mesh?body.palette[0]:material.fillFor(orange);
    const Color clear=rgb(color,0),solid=rgb(color,BYTE(255*material.fillOpacity));
    LinearGradientBrush fill(shoulder-padding,grip+padding,clear,solid);
    Color colors[]={clear,clear,solid,solid};
    const float span=distance+40.f;
    REAL stops[]={0,20.f/span,29.f/span,1};
    fill.SetInterpolationColors(colors,stops,4);
    // The shoulder end fades out where it leaves the body; a hood that reaches it is painted
    // over the arm afterwards, so the hem's own edge stays the one line the player reads
    // there instead of a cut arm and a faded end showing through.
    g.FillPath(&fill, &coat);
    auto paint=[&](const svg_asset::Asset* asset,bool wrist){
        if(!body.mesh){skinPaint(g,asset,pose,orange);return;}
        if(!asset)return;
        for(size_t i=0;i<asset->count;++i){
            auto layer=asset->layers[i];
            if(layer.fill!=svg_asset::none)layer.fill=body.palette[wrist?2:0];
            if(layer.stroke!=svg_asset::none)layer.stroke=body.palette[wrist?2:1];
            svg_asset::Asset tinted{asset->name,&layer,1};skinPaint(g,&tinted,pose);
        }
    };
    paint(outlineArt, false);
    paint(wristArt, true);
}
}
