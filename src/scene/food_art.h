#pragma once
inline unsigned riceTint(unsigned,unsigned,float);
inline bool ingredientShape(Graphics& g,int kind,BYTE alpha){
    switch(kind){
    case soybeanPaste:
        oval(g,0x68451F,-5,-3.3f,10,6.6f,alpha);oval(g,0x97642D,-4,-3,8,4.8f,alpha);
        for(int n=0;n<3;++n){oval(g,0xC8984D,-3+n*2.5f,-1.5f+(n%2),2.9f,2.1f,alpha);}
        line(g,0xDFBA71,1,-2.8f,-2.2f,-.7f,-2.6f,alpha);break;
    case spice13: case pepperPowder:{
        const unsigned base=kind==spice13?0xB9A386:0x8D7357;
        oval(g,base,-3.5f,-2,7,4,alpha);
        for(int n=0;n<7;++n)oval(g,n%2?0x695443:0xC7B08C,float((n*7)%8)-4,float((n*3)%5)-2,kind==spice13?.65f:1.2f,.7f,alpha);
        break;}
    case vinegar:case darkSoy:case oyster:{
        unsigned base=kind==vinegar?0x49291D:(kind==darkSoy?0x251A16:0x56311C);
        oval(g,base,-4,-2.7f,8,5.4f,alpha);
        line(g,kind==vinegar?0xB78148:0xA67C50,1,-2.6f,-1.8f,-.7f,-2.1f,alpha);break;}
    case garlic:
        oval(g,0xC7C49B,-3.5f,-1.8f,3.6f,3.5f,alpha);oval(g,0xF7EFCC,-3.2f,-2.3f,3,3,alpha);
        oval(g,0xE3D7AB,.1f,-1,3.8f,2.7f,alpha);line(g,0xFFFFEB,.8f,.7f,-1,2,-1.2f,alpha);break;
    case chiliOil:
        oval(g,0xE7832F,-4.2f,-2.7f,8.4f,5.4f,BYTE(alpha*.85f));
        for(int n=0;n<5;++n)oval(g,n%2?0x962F21:0xB84122,float((n*7)%7)-3,float((n*3)%4)-1.6f,1.8f,1.2f,alpha);
        line(g,0xF8D58C,1,0,0,1,.3f,alpha);break;
    case pickledPepper:{
        GraphicsPath p;p.AddBezier(-5.f,1.f,-4.f,-4.f,0.f,-3.f,2.f,-1.f);
        p.AddBezier(2.f,-1.f,5.f,2.f,2.f,3.f,-5.f,1.f);shape(g,p,0xC84932,0x873C2C,.6f);
        line(g,0x487943,1.4f,1,-2,3,-4,alpha);oval(g,0xF3DFA0,-3,0,1.4f,1,alpha);
        line(g,0x739850,2.3f,0,3,4,1,alpha);break;}
    case lard:
        oval(g,0xCBC9B5,-4.7f,-2.5f,9.4f,5.7f,alpha);oval(g,0xFFFBE9,-4.2f,-3,8.4f,5.3f,alpha);
        line(g,0xFFFFFF,1.2f,-2.7f,-1.5f,.6f,-2,alpha);break;
    case chineseChive:
        line(g,0xC3B560,2.2f,-5,2,4,-2,alpha);line(g,0xEEE4A1,1.4f,-5,1,4,-3,alpha);
        line(g,0xAAB65E,1.4f,-1,3,5,0,alpha);break;
    case cabbage:{
        GraphicsPath p;p.AddBezier(-5.f,1.f,-1.f,-5.f,1.f,3.f,5.f,-2.f);
        p.AddLine(5.f,-2.f,4.f,2.f);p.AddBezier(4.f,2.f,0.f,5.f,-1.f,-1.f,-5.f,4.f);
        shape(g,p,0xC6DC94,0x79975E,.65f);line(g,0xF0EFC6,.9f,-3,2,3,0,alpha);break;}
    case greens:
        line(g,0xBDCB8A,2,-4,4,1,-1,alpha);oval(g,0x32664A,-2,-4,6.5f,6,alpha);
        line(g,0x77A66C,1,-.4f,1,2,-3,alpha);break;
    case beef:{
        GraphicsPath p;p.AddBezier(-5.f,2.f,-6.f,-3.f,-1.f,-5.f,3.f,-2.f);
        p.AddBezier(3.f,-2.f,7.f,2.f,1.f,5.f,-5.f,2.f);shape(g,p,0x895238,0x5D3A2C,.8f);
        line(g,0xBD8D68,.9f,-3,-1,1,1,alpha);line(g,0xB08160,.7f,0,-2,3,0,alpha);break;}
    case pork:
        line(g,0xA36954,3,-5,2,4,-2,alpha);line(g,0xD2A18A,1.9f,-5,1,4,-3,alpha);break;
    case belly:
        line(g,0xA56F58,6,-4,2,4,-2,alpha);line(g,0xF0D9BA,3.8f,-4,1.5f,4,-2.5f,alpha);
        line(g,0xC88C75,1.8f,-4,.2f,4,-3.8f,alpha);break;
    case sausageDice:case ham:{
        PointF p[]={{-3,-3},{3,-3},{4,2},{-2.5f,3.5f}};
        SolidBrush b(rgb(kind==ham?0xDA988C:0xAB5147,alpha));g.FillPolygon(&b,p,4);
        line(g,kind==ham?0xA86963:0x7C3933,.8f,-3,-3,-2.5f,3.5f,alpha);
        oval(g,0xF6D6B7,-1,-1,1.5f,1.2f,alpha);if(kind==sausageDice)oval(g,0xEEC6A7,1,.5f,1.2f,1,alpha);break;}
    case shrimp:{
        GraphicsPath p;p.AddBezier(4.f,-2.f,-3.f,-6.f,-6.f,0.f,-2.f,3.f);
        p.AddBezier(-2.f,3.f,1.f,5.f,5.f,2.f,2.f,0.f);p.AddBezier(2.f,0.f,0.f,2.f,-2.f,0.f,1.f,-2.f);
        shape(g,p,0xF4D2B9,0xCE927B,.7f);
        line(g,0xDFA58E,1,-3,-1,-1,0,alpha);line(g,0xDFA58E,.9f,-2,2,0,2,alpha);
        line(g,0xE5A180,2,3,-2,5,-3,alpha);break;}
    case hairyCrab:case swimmingCrab:{
        GraphicsPath p;p.AddLine(-6.f,2.f,-4.f,-4.f);p.AddLine(-4.f,-4.f,2.f,-5.f);
        p.AddLine(2.f,-5.f,kind==swimmingCrab?7.f:5.f,1.f);p.AddLine(5.f,1.f,1.f,4.f);
        shape(g,p,0xD87B3D,0x8C4A2B,.8f);line(g,0xF0BD78,1,-3,-3,1,-3,alpha);
        line(g,0xF7E9CB,3,-3,2,2,2,alpha);line(g,0xAD5730,1.2f,4,0,7,2,alpha);break;}
    case pickledBeans:
        line(g,0x52643E,4,-3,1,3,-1,alpha);oval(g,0xB5BB79,1,-2,3.4f,3,alpha);
        oval(g,0x566638,2,-1.3f,1.3f,1.3f,alpha);break;
    case preservedMustard:
        line(g,0x937246,3.5f,-3,1,1,-1,alpha);line(g,0xC6A46B,2,-2,-1,3,1,alpha);break;
    case intestine:
        oval(g,0xA97850,-5,-3,10,6,alpha);oval(g,0xE8C896,-3.6f,-2,7.2f,4,alpha);
        oval(g,0x785436,-2.1f,-1,4.2f,2.4f,alpha);line(g,0xC79769,1,-4,2,-1,3,alpha);break;
    case offal:{
        PointF p[]={{-4,-2},{1,-4},{5,0},{1,4},{-4,2}};SolidBrush b(rgb(0x8B6350,alpha));g.FillPolygon(&b,p,5);
        for(int n=0;n<3;++n)line(g,0xC29B77,.8f,-3+n*2,-1,0+n*1.3f,2,alpha);break;}
    default:return false;
    }
    return true;
}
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
    if(kind==riceNoodles){
        for(unsigned n=0;n<3;++n){
            auto points=noodleCurve(kind,seed*3+n,flex);
            for(auto& point:points){point.y+=(float(n)-1)*1.3f;point.x+=(float(n)-1)*.7f;}
            GraphicsPath path;noodlePath(path,points);
            Pen shadow(rgb(foodTint(0xD4C49D,p,blend),alpha),1.65f),light(rgb(foodTint(ivory,p,blend),alpha),1.12f);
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
        Pen edge(rgb(foodTint(0xBFB18C,p,blend),alpha),.75f);edge.SetLineJoin(LineJoinRound);
        g.FillPath(&fill,&ribbon);g.DrawPath(&edge,&ribbon);
        GraphicsPath highlight;noodlePath(highlight,shine);
        Pen light(rgb(foodTint(0xFFF9E3,p,blend),alpha),.8f);g.DrawPath(&light,&highlight);
    }
}
inline void stapleMorsel(Graphics& g,int kind,float x,float y,float size,float angle,const Portions& p,float blend,BYTE alpha=255,unsigned seed=0,NoodleFlex flex={}){
    auto state=g.Save();g.TranslateTransform(x,y);g.RotateTransform(angle);g.ScaleTransform(size,size);
    auto thread=[&](unsigned c,float width,PointF a,PointF b,PointF d,PointF e){
        Pen pen(rgb(foodTint(c,p,blend),alpha),width);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
        g.DrawBezier(&pen,a,b,d,e);
    };
    const float soyStain=p[soy]?std::min(.4f,float(std::log1p(double(p[soy])))*.11f):0;
    const unsigned ivory=riceTint(0xFFF0C9,0xD2A16A,soyStain);
    switch(kind){
    case rice:
        line(g,foodTint(0xCBA36C,p,blend),2.8f,-2,-.5f,2,.5f,alpha);
        line(g,foodTint(ivory,p,blend),2.1f,-2,-1,2,0,alpha);break;
    case instantNoodles:
        for(int n=0;n<2;++n){
            const float yy=n*2.1f-1;
            thread(0xB98744,2.6f,{-6,yy},{-5,yy-6},{-1,yy+5},{1,yy-1});
            thread(0xFFDB83,1.8f,{-6,yy-.5f},{-5,yy-6.5f},{-1,yy+4.5f},{1,yy-1.5f});
            thread(0xF0C06C,2, {1,yy-1},{3,yy-5},{4,yy+4},{7,yy});
        }break;
    case riceNoodles:case wideNoodles:
        softNoodle(g,kind,seed,p,blend,ivory,alpha,flex);break;
    case riceCake:
        oval(g,foodTint(0xC8BA99,p,blend),-6.6f,-3,13.2f,7.5f,alpha);
        oval(g,foodTint(ivory,p,blend),-6.4f,-4.2f,12.8f,7,alpha);
        line(g,foodTint(0xFFFBE9,p,blend),1,-3.5f,-2.3f,1,-3.2f,alpha);break;
    case pancake:
        thread(0x916038,4.1f,{-7,2},{-1,-2},{2,2},{7,-1});
        thread(0xE5BB78,2.9f,{-7,1},{-1,-3},{2,1},{7,-2});
        oval(g,0xA37345,-3,-1,1.4f,1,alpha);oval(g,0xB5864C,3,-1,1.1f,.9f,alpha);break;
    }
    g.Restore(state);
}
