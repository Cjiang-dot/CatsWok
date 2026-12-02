#pragma once
inline unsigned riceTint(unsigned,unsigned,float);
inline unsigned foodTint(unsigned base,const Portions& p,float blend){
    const float brown=std::min(.63f,float(std::log1p(double(p[darkSoy])))*.20f+
        float(std::log1p(double(p[soybeanPaste])))*.12f+float(std::log1p(double(p[oyster])))*.10f);
    const float red=std::min(.35f,float(std::log1p(double(p[chiliOil])))*.13f);
    const float cooked=.25f+.75f*std::clamp(blend/90.f,0.f,1.f);
    return riceTint(riceTint(base,0x986334,brown*cooked),0xC65C2C,red*cooked);
}
inline void noodlePath(GraphicsPath& path,const NoodleCurve& points){
    for(int i=0;i<12;++i){
        const auto a=points[i],b=points[i+1];
        const auto before=points[std::max(0,i-1)],after=points[std::min(12,i+2)];
        const auto c=a+(b-before)*(1.f/6),d=b-(after-a)*(1.f/6);
        path.AddBezier(a.x,a.y,c.x,c.y,d.x,d.y,b.x,b.y);
    }
}
inline void softNoodle(Graphics& g,int kind,unsigned seed,const Portions& p,float blend,unsigned ivory,BYTE alpha,NoodleFlex flex){
    using svg_asset::compiled::find;
    static constexpr auto* thin=find("staples/rice-noodle");
    static constexpr auto* wide=find("staples/wide-noodle");
    static_assert(thin && wide && thin->count==2 && wide->count==2,"noodle style SVG missing");
    if(kind==riceNoodles){
        for(unsigned n=0;n<3;++n){
            auto points=noodleCurve(kind,seed*3+n,flex);
            for(auto& point:points){point.y+=(float(n)-1)*1.3f;point.x+=(float(n)-1)*.7f;}
            GraphicsPath path;noodlePath(path,points);
            Pen shadow(rgb(foodTint(thin->layers[0].stroke,p,blend),alpha),thin->layers[0].width),
                light(rgb(foodTint(ivory,p,blend),alpha),thin->layers[1].width);
            shadow.SetStartCap(LineCapRound);shadow.SetEndCap(LineCapRound);
            light.SetStartCap(LineCapRound);light.SetEndCap(LineCapRound);
            g.DrawPath(&shadow,&path);g.DrawPath(&light,&path);
        }
    }else{
        const auto points=noodleCurve(kind,seed,flex);NoodleCurve left{},right{},shine{};
        for(int i=0;i<13;++i){
            const auto tangent=points[std::min(12,i+1)]-points[std::max(0,i-1)];
            const auto normal=kitchen::Vec{-tangent.y,tangent.x}*(1.f/std::max(.01f,tangent.length()));
            const float width=2.45f*(.84f+.16f*std::sin(i*.5f+seed*.7f));
            left[i]=points[i]+normal*width;right[12-i]=points[i]-normal*width;
            shine[i]=points[i]+normal*(width*.45f);
        }
        GraphicsPath ribbon;noodlePath(ribbon,left);
        ribbon.AddLine(left[12].x,left[12].y,right[0].x,right[0].y);noodlePath(ribbon,right);
        ribbon.CloseFigure();SolidBrush fill(rgb(foodTint(ivory,p,blend),alpha));
        Pen edge(rgb(foodTint(wide->layers[0].stroke,p,blend),alpha),wide->layers[0].width);edge.SetLineJoin(LineJoinRound);
        g.FillPath(&fill,&ribbon);g.DrawPath(&edge,&ribbon);
        GraphicsPath highlight;noodlePath(highlight,shine);
        Pen light(rgb(foodTint(wide->layers[1].stroke,p,blend),alpha),wide->layers[1].width);g.DrawPath(&light,&highlight);
    }
}
inline void stapleMorsel(Graphics& g,int kind,float x,float y,float size,float angle,const Portions& p,float blend,BYTE alpha=255,unsigned seed=0,NoodleFlex flex={}){
    auto state=g.Save();g.TranslateTransform(x,y);g.RotateTransform(angle);g.ScaleTransform(size,size);
    const float soyStain=p[soy]?std::min(.4f,float(std::log1p(double(p[soy])))*.11f):0;
    const unsigned ivory=riceTint(0xFFF0C9,0xD2A16A,soyStain);
    using svg_asset::compiled::find;
    static constexpr auto* grain=find("staples/rice");
    static constexpr auto* instant=find("staples/instant-noodles");
    static constexpr auto* cakes=find("staples/rice-cake");
    static constexpr auto* cakesFlat=find("staples/pancake");
    static_assert(grain && instant && cakes && cakesFlat,"staple SVG missing");
    if(kind==riceNoodles || kind==wideNoodles)softNoodle(g,kind,seed,p,blend,ivory,alpha,flex);
    else if(const auto* base=kind==rice?grain:kind==instantNoodles?instant:kind==riceCake?cakes:kind==pancake?cakesFlat:nullptr){
        svg_asset::renderPaint(g,*base,alpha,[&](std::size_t i,unsigned c){
            if(kind==pancake && i>=2)return c; // toasted spots have a fixed palette
            if((kind==rice || kind==riceCake) && i==1)c=ivory;
            return foodTint(c,p,blend);
        });
    }
    g.Restore(state);
}
