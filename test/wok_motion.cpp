#include "core/wok_motion.h"
#include <cstdio>
#include <cstdlib>

using namespace kitchen;
static int food(std::string id){return plugins::content().local.at(plugins::content().find("core:ingredient/"+id));}
const int egg=food("egg"),sausage=food("sausage"),scallion=food("scallion"),salt=food("salt"),soy=food("soy");

bool grounded(const Grain& grain){
    return grain.phase==GrainPhase::resting || grain.phase==GrainPhase::settling;
}

void require(bool passed,const char* message){
    if(!passed){std::fprintf(stderr,"%s\n",message);std::exit(1);}
}

bool advance(Motion& motion,Vec movement={},float dt=1.f/60){
    motion.now+=dt;
    motion.pointer(movement,dt);
    bool caught=false;
    for(int i=0;i<4;++i)caught=motion.step(dt/4) || caught;
    return caught;
}

void checkWallLanding(bool topping){
    Motion motion;
    for(auto& grain:motion.grains)grain.phase=GrainPhase::gone;
    Grain particle;
    particle.pos={46,0};
    particle.z=motion.surface(particle.pos)+.1f;
    particle.vz=-100;
    particle.velocity={24,0};
    particle.phase=GrainPhase::airborne;
    Grain* grain=&motion.grains[0];
    if(topping){
        motion.toppings.add(egg);motion.landedPieces=1;
        motion.pieces[0].id=0;
        grain=&motion.pieces[0].grain;
        particle.volume=2.6f;
    }
    *grain=particle;
    advance(motion);
    const float contactRadius=(grain->pos-motion.pan).length();
    const float contactHeight=grain->z;
    for(int i=0;i<120;++i)advance(motion);
    require((grain->pos-motion.pan).length()<contactRadius*.6f,"Food sticks to its impact point on the wall");
    require(grain->z<contactHeight-5,"Food does not descend to the lower bowl surface");
    require(std::abs(grain->z-motion.surface(grain->pos)-grain->layer)<.01f,"Food separates from its support");
    require(grain->phase==GrainPhase::resting,"Food never comes to rest after sliding");
}

void checkSendAndToss(Vec direction){
    Motion motion;
    for(int i=0;i<10;++i)advance(motion,direction*10,.04f);
    require(grounded(motion.grains[0]),"Slow send triggers a toss");
    advance(motion,direction*(-36),.025f);
    const Vec heldPan=motion.pan;
    const Vec heldCenter{190+heldPan.x,218+heldPan.y*kitchenIso};
    const float heldAngle=motion.wokPose().angle;
    require(motion.grains[0].phase==GrainPhase::climbing,"Reverse fast pull does not trigger a toss");
    float travel=0,rotation=0,catchTime=0;
    int catches=0;
    bool checkedFlight=false;
    for(int i=0;i<80;++i){
        if(!checkedFlight){
            auto grain=motion.grains[0];
            if(grain.phase==GrainPhase::airborne && grain.vz>0){
                Vec projection=motion.project(grain);
                constexpr float dt=1.f/240;
                motion.now+=dt;motion.step(dt);
                const auto& moved=motion.grains[0];
                require((moved.pos-grain.pos-grain.velocity*dt).length()<.01f,"Airborne horizontal motion changes");
                require(std::abs(moved.z-(grain.z+grain.vz*dt-.5f*4100*dt*dt))<.01f,"Airborne gravity changes");
                require((motion.project(grain)-projection).length()<.01f,"Empty pan pulls airborne food with it");
                checkedFlight=true;
            }
        }
        if(advance(motion)){++catches;catchTime=(i+1)/60.f+.025f;}
        travel=std::max(travel,(motion.wokPose().center-heldCenter).length());
        rotation=std::max(rotation,std::abs(motion.wokPose().angle-heldAngle));
    }
    require(checkedFlight,"No airborne trajectory checked");
    require(travel<.001f && rotation<.001f,"Automatic toss moves the pot after the mouse stops");
    require(catches==1 && catchTime>=.54f && catchTime<.7f,"Toss cadence changes");
    require((motion.pan-heldPan).length()<.01f,"Held pan returns towards the neutral position");
    require((motion.wokPose().center-heldCenter).length()<.01f,"Catch pose fails to settle at the held position");
    for(const auto& grain:motion.grains)require(grain.phase!=GrainPhase::gone,"Main rice mass escapes the receiving bowl");
}

void finishHeavyByHand(Motion& motion){
    for(int i=0;i<10;++i)require(!advance(motion,{10,0},.04f),"Slow send serves the heavy meal early");
    std::array<Vec,grainCount> rice{};
    for(int i=0;i<grainCount;++i)rice[i]=motion.project(motion.grains[i]);
    const auto topId=motion.landedPieces-1;
    const auto* top=motion.toppingParticle(topId);
    const Vec topBefore=top?motion.project(*top):Vec{};
    motion.now+=.025;motion.pointer({-36,0},.025f);
    require(motion.finishingHeavyToss(),"The ready heavy pot ignores the normal send-and-pull gesture");
    for(int i=0;i<grainCount;++i)
        require((motion.project(motion.grains[i])-rice[i]).length()<.002f,"Manual finishing toss teleports the staple at takeoff");
    if(top)require((motion.project(*motion.toppingParticle(topId))-topBefore).length()<.002f,
                   "Manual finishing toss straightens or teleports the curled tower");
    int events=0;
    for(int i=0;i<100;++i)if(advance(motion))++events;
    require(events==1 && motion.completedHeavy,"One manual heavy toss does not complete exactly once on landing");
}

void checkHeavyFinish(){
    Motion motion;PortionBag ingredients{};ingredients[sausage]=336;motion.restorePot(ingredients);
    require(motion.pileTop()<motion.eyeLine && motion.isHeavy(),"Tall pile is not recognised above the eyes");
    for(int i=0;i<20;++i)advance(motion,{i%2?12.f:-12.f,0});
    require(motion.heavyTarget>=5.f/3 && motion.heavyTarget<=5,"Heavy duration exceeds the agreed range");
    const float worked=motion.heavyWorked,target=motion.heavyTarget;
    for(int i=0;i<40;++i)advance(motion);
    require(motion.heavyWorked==worked,"Pausing loses or advances heavy progress");
    motion.season(motion.now,egg);
    for(int i=0;i<400 && !motion.awaitingHeavyToss();++i)
        require(!advance(motion,{i%2?12.f:-12.f,0}),"Heavy countdown serves automatically");
    require(motion.awaitingHeavyToss() && motion.heavyTarget==target && !motion.completedHeavy,
            "Full heavy charge does not wait for a manual finishing toss");
    for(int i=0;i<100;++i)require(!advance(motion,{i%2?12.f:-12.f,0}),"Uniform shaking automatically serves the ready meal");
    for(const auto& g:motion.grains)require(grounded(g),"Full heavy charge launches an automatic rice toss");
    const Vec targetBefore=motion.panTarget;
    advance(motion,{3,1});
    require((motion.panTarget-targetBefore-Vec{3,1}*.102f).length()<.001f,"Ready heavy state suspends mouse following");
    finishHeavyByHand(motion);
    motion.finishPot();
    require(motion.boxedToppings.count==337 && !motion.isHeavy(),"Heavy completion loses the boxed ingredients");
}

void checkNormalFollow(){
    for(int ingredient=0;ingredient<ingredientCount();++ingredient){
        for(int amount:{1,8,24}){
            Motion riceOnly;
            Motion withFood=riceOnly;
            PortionBag portions{};portions[ingredient]=amount;
            withFood.restorePot(portions);
            require(!withFood.isHeavy(),"Normal follow fixture is unexpectedly heavy");
            for(Vec move:{Vec{2,0},Vec{3,1},Vec{1,2},Vec{-2,-1},Vec{-3,0},Vec{},Vec{}}){
                advance(riceOnly,move);advance(withFood,move);
                require((riceOnly.pan-withFood.pan).length()<.0001f,"Adding food changes normal pan follow");
            }
        }
    }
}

void checkFreshAndCookedMotion(){
    Motion fresh;
    PortionBag portions{};portions[egg]=16;portions[sausage]=8;
    fresh.restorePot(portions,1);
    Motion cooked=fresh;
    for(auto& g:fresh.grains)g.fresh=true;
    for(int i=0;i<24;++i)fresh.pieces[i].grain.fresh=true;
    for(int frame=0;frame<100;++frame){
        Vec move{float(std::cos(frame*.17)*2),float(std::sin(frame*.17))};
        advance(fresh,move);advance(cooked,move);
        for(int i=0;i<grainCount;++i){
            require((fresh.grains[i].pos-cooked.grains[i].pos).length()<.001f &&
                    (fresh.grains[i].velocity-cooked.grains[i].velocity).length()<.001f,
                    "Fresh rice and cooked rice use different sliding rules");
        }
        for(int i=0;i<24;++i){
            const auto& a=fresh.pieces[i].grain;const auto& b=cooked.pieces[i].grain;
            require((a.pos-b.pos).length()<.001f && (a.velocity-b.velocity).length()<.001f,
                    "Fresh toppings and cooked toppings use different sliding rules");
        }
    }
    Motion incoming;incoming.restorePot(portions,1);
    advance(incoming,{10,0});
    Vec velocity{};
    for(const auto& g:incoming.grains)velocity=velocity+g.velocity;
    for(int i=0;i<24;++i)velocity=velocity+incoming.pieces[i].grain.velocity;
    velocity=velocity*(1.f/(grainCount+24));
    require(velocity.length()>6,"Moving pile fixture is stationary");
    incoming.season(incoming.now-.31,egg);incoming.step(0);
    require((incoming.pieces[24].grain.velocity-velocity).length()<.001f,
            "Newly landed topping does not inherit the moving pile's velocity");
}

void checkHeavyHeight(){
    Motion low;PortionBag portions{};portions[sausage]=96;low.restorePot(portions);
    require(low.pileTop()>low.eyeLine && !low.isHeavy(),"Ingredient count triggers heavy mode below the eyes");
    portions={};portions[salt]=10000;portions[soy]=10000;
    low.restorePot(portions);
    require(!low.isHeavy(),"Non-piled seasoning triggers heavy mode");
    portions={};portions[egg]=1;low.restorePot(portions);
    auto& top=low.pieces[0].grain;
    top.pos=low.pan;top.phase=GrainPhase::resting;
    const float kitchenY=218+(low.eyeLine+1-240)/.92f;
    top.z=(256-kitchenY)/low.cameraUp();
    low.updateHeavyPile();
    require(!low.isHeavy(),"Heavy mode starts before the visible pile reaches the eyes");
    top.z+=2/(.92f*low.cameraUp());low.updateHeavyPile();
    require(low.isHeavy() && low.heavySeconds()>=5.f/3 && low.heavySeconds()<1.85f,
            "Crossing the eye line does not activate short heavy finishing");
    top.z+=120/low.cameraUp();
    require(low.heavySeconds()==5,"Tall heavy pile is not capped at five seconds");
    low.finishPot();require(!low.isHeavy(),"Serving does not clear height qualification");
    low.restorePot(portions);
    auto& airborne=low.pieces[0].grain;
    airborne.flightView=low.currentView();airborne.phase=GrainPhase::airborne;airborne.z=300;
    low.updateHeavyPile();
    require(!low.isHeavy(),"Airborne food above the head triggers heavy mode");
    Motion wrapper;
    wrapper.heavyAllowed=false;
    wrapper.restorePot(portions,0,500,1500,true);
    wrapper.pieces[0].grain.z=420;
    wrapper.updateHeavyPile();
    require(!wrapper.isHeavy() && wrapper.heavyWorked==0 && wrapper.heavyTarget==0,
            "A wrapper pot can restore or qualify as a heavy wok");
    // Isolate the particle path from the pile height to check both integer boundaries.
    for(int tier:{1,2}){
        Motion loaded;
        loaded.heavyTier=tier;
        loaded.heavyCapacity=tier==1?108:216;
        const int startsAt=tier==1?74:98;
        loaded.landedPieces=startsAt-1;
        loaded.updateHeavyPile();
        require(!loaded.isHeavy(),"The wok qualifies below its landed-particle threshold");
        loaded.landedPieces=startsAt;
        loaded.updateHeavyPile();
        require(loaded.isHeavy() && loaded.heavySeconds()>=5.f/3 && loaded.heavySeconds()<1.70f,
                "A wok at the particle threshold must qualify with a short charge");
        loaded.landedPieces=loaded.heavyCapacity;
        const float fullSeconds=tier==1?5.f/3+1.13f:5.f/3+2.63f;
        require(std::abs(loaded.heavySeconds()-fullSeconds)<.001f,"The full-wok charge limit changed");
    }

    Motion second;
    second.heavyTier=2;
    second.heavyCapacity=216;
    portions={};portions[sausage]=108;
    second.restorePot(portions);
    second.updateHeavyPile();
    require(second.isHeavy(),"The second wok cannot qualify with 108 single-particle solid portions");

    Motion unlimited;
    unlimited.heavyTier=3;
    portions={};portions[egg]=1;
    unlimited.restorePot(portions);
    unlimited.pieces[0].grain.z=420;
    unlimited.updateHeavyPile();
    require(unlimited.isHeavy(),"The unlimited wok cannot qualify by pile height");
}

void checkHeavyTowerSway(){
    Motion motion;PortionBag portions{};portions[sausage]=336;motion.restorePot(portions);
    const float height=motion.pieces[335].grain.layer;
    float topSway=0,baseSway=0;
    for(int i=0;i<50;++i){
        advance(motion,{i%16<8?30.f:-30.f,0});
        const auto& top=motion.pieces[335].grain;
        const auto& base=motion.grains[0];
        topSway=std::max(topSway,(top.pos-motion.pan-top.towerOffset).length());
        baseSway=std::max(baseSway,(base.pos-motion.pan-base.towerOffset).length());
        require(std::abs(top.layer-height)<.01f,"Heavy tower loses its stacked height while swaying");
        require((top.pos-motion.pan-top.towerOffset).length()<=16.01f,"Heavy tower falls away from its support");
    }
    require(!motion.completedHeavy,"Heavy charge completes before its required time");
    require(topSway>baseSway+1,"Heavy tower layers do not sway at different rates");
    for(int i=0;i<180;++i)advance(motion);
    require(std::abs(motion.pieces[335].grain.layer-height)<.01f,"Heavy tower collapses after the player stops");
    require(motion.pileTop()<motion.eyeLine,"Heavy tower falls below the eyes before the final toss");
    Motion restored;restored.restorePot(portions,7,1000,4000,true);
    require(restored.pileTop()<restored.eyeLine && restored.heavyWorked==1 && restored.heavyTarget==4,
            "Reloading a heavy serving flattens its tower or loses charge");
    restored.restorePot(portions,0,9000,9000,true);
    require(restored.heavyWorked==5 && restored.heavyTarget==5,"Restored heavy charge exceeds five seconds");
    std::printf("Heavy tower sway top %.2f, base %.2f.\n",topSway,baseSway);
}

void checkFlatPilesAndBoxing(){
    Motion normal;PortionBag small{};small[egg]=16;normal.restorePot(small);
    require(!normal.isHeavy(),"Flat normal pile fixture unexpectedly enters heavy mode");
    for(int i=0;i<16;++i)
        require(normal.pieces[i].grain.restOffset.y==0,"Fresh ingredients retain independent front/back offsets");

    Motion motion;PortionBag portions{};portions[egg]=336;motion.restorePot(portions);
    auto checkPlane=[&](){
        float riceDepth=0;
        for(const auto& g:motion.grains){
            require(!g.flatTower,"Heavy mode buries the staple in the topping tower");
            riceDepth=std::max(riceDepth,std::abs(g.pos.y-motion.pan.y));
        }
        require(riceDepth>5,"Heavy mode removes the visible staple base");
        for(auto i=0LL;i<motion.landedPieces;++i)
            if(auto* g=motion.toppingParticle(i))require(std::abs(g->pos.y-motion.pan.y)<.001f,
                                                       "Heavy topping accumulates front/back depth");
    };
    checkPlane();
    for(int i=0;i<30;++i){advance(motion,{i%12<6?2.f:-2.f,1.f});checkPlane();}
    motion.season(motion.now,sausage);
    // Boxing must include the pending last sprinkle without a falling sequence.
    motion.finishPot();
    require(motion.boxedToppings.count==337 && !motion.isHeavy(),"Direct boxing loses pending ingredients or keeps heavy mode");
    require(motion.boxedToppings.kind(336)==sausage,"Direct boxing changes the last ingredient");
    for(const auto& g:motion.grains)
        require(grounded(g) && g.opacity==1,"Direct boxing fails to start the next staple immediately");

    Motion complete;complete.restorePot(portions,0,5000,5000,true);
    require(!advance(complete) && complete.awaitingHeavyToss(),"Reloaded completed charge does not wait for the finishing gesture");
    require(!advance(complete),"Reloaded completed charge automatically serves");
    finishHeavyByHand(complete);
}

void checkRibbonBending(){
    Motion motion;PortionBag portions{};portions[egg]=336;motion.restorePot(portions);
    float curvature=0,travel=0;bool reversed=false;
    for(int frame=0;frame<150;++frame){
        advance(motion,{float(6*std::sin(frame*.19f)),0});
        const auto a=motion.ribbonOffset(50),b=motion.ribbonOffset(100);
        const auto c=motion.ribbonOffset(150),d=motion.ribbonOffset(200);
        curvature=std::max(curvature,std::abs(b.x-d.x*.5f));
        travel=std::max(travel,std::abs(d.x));
        reversed|=(b.x-a.x)*(d.x-c.x)<-2;
        require(motion.toppings.count==336,"Ribbon sway loses ingredient quantities");
    }
    require(curvature>7 && reversed,"Heavy pile only leans as a straight tower instead of bending into an S curve");
    require(travel>15,"Heavy ribbon barely moves under repeated stirring");
    for(int i=0;i<300;++i)advance(motion);
    require(std::abs(motion.ribbonOffset(200).x)<.5f,"Ribbon keeps moving after the player stops");
    for(int i=0;i<240;++i)advance(motion,{20,0});
    require(std::abs(motion.ribbonOffset(300).x)<=60.01f,"Holding one direction bends the tower outside the scene");
    std::printf("Ribbon curvature %.2f, tip travel %.2f, S curve %d.\n",curvature,travel,reversed);
}

void checkHeavyStapleContinuity(){
    for(int cooked:{0,1}){
        Motion motion;PortionBag portions{};portions[egg]=16;portions[sausage]=8;motion.restorePot(portions,cooked);
        auto& top=motion.pieces[23].grain;top.z=240;
        std::array<Vec,grainCount> before{};
        for(int i=0;i<grainCount;++i)before[i]=motion.project(motion.grains[i]);
        motion.updateHeavyPile();
        require(motion.isHeavy(),"Staple continuity fixture does not reach heavy mode");
        for(int i=0;i<grainCount;++i)
            require((motion.project(motion.grains[i])-before[i]).length()<.002f,"Entering heavy mode moves the staple");
        auto bowlCoordinates=[&](const Grain& grain){
            const auto pose=motion.wokPose();const Vec p=motion.project(grain)-pose.center;
            const float c=std::cos(pose.angle),s=std::sin(pose.angle);
            return Vec{c*p.x+s*p.y,(-s*p.x+c*p.y)/motion.rimHeight()};
        };
        for(int i=0;i<grainCount;++i)before[i]=bowlCoordinates(motion.grains[i]);
        for(int frame=0;frame<420;++frame){
            if(frame%2==0)motion.season(motion.now,frame%6==0?scallion:egg);
            advance(motion,{float(4*std::sin(frame*.11)),float(4*std::cos(frame*.08))});
            for(int i=0;i<grainCount;++i){
                const auto& grain=motion.grains[i];
                require(grain.opacity==1 && grounded(grain),"Staple disappears while heavy ingredients accumulate");
                require((bowlCoordinates(grain)-before[i]).length()<.003f,
                        "Heavy stirring or new ingredients reshape or move the staple base");
            }
        }
    }
}

void checkLongIngredientStream(){
    Motion motion;
    float earlier=0;
    for(int i=0;i<1400;++i){
        motion.now+=.01;motion.season(motion.now-.31,sausage);motion.step(0);
        if(i==799)earlier=motion.pieces[i%ToppingPile::capacity].grain.restLayer;
    }
    const auto* last=motion.toppingParticle(1399);
    require(last && std::abs(last->restLayer-earlier)<10,"Discarded ingredient slots leave phantom pile support");
    require(motion.toppings.count==1400 && motion.landedPieces==1400,"Long ingredient stream loses quantities");
}

void checkGravityAfterRest(bool topping,Vec direction){
    Motion motion;
    for(auto& grain:motion.grains)grain.phase=GrainPhase::gone;
    Grain particle;
    particle.pos={46,0};particle.z=motion.surface(particle.pos)+.1f;
    particle.vz=-100;particle.phase=GrainPhase::airborne;
    Grain* grain=&motion.grains[0];
    if(topping){
        motion.toppings.add(egg);motion.landedPieces=1;
        motion.pieces[0].id=0;grain=&motion.pieces[0].grain;
        particle.volume=2.6f;
    }
    *grain=particle;
    for(int i=0;i<90;++i)advance(motion);
    // Move gently after the initial landing has finished, then hold the tilted
    // bowl. Its contents should seek the low part instead of a saved anchor.
    for(int i=0;i<60;++i)advance(motion,direction*2);
    const Vec held=motion.pan;
    for(int i=0;i<180;++i)advance(motion);
    require((motion.pan-held).length()<.001f,"Grounded gravity moves the player's held pan");
    require((grain->pos-motion.pan).length()<8,"Gentle stirring pins food to the wall after it has rested");
    require(grain->z-motion.surface(grain->pos)<2,"A single particle floats above the bottom");
}

void checkPileAfterGentleStir(){
    Motion motion;
    PortionBag portions{};portions[egg]=16;portions[sausage]=8;
    motion.restorePot(portions);
    for(int i=0;i<10;++i)advance(motion,{10,0},.04f);
    advance(motion,{-36,0},.025f);
    for(int i=0;i<120;++i)advance(motion);
    for(int i=0;i<120;++i)
        advance(motion,{float(std::cos(i*.11)*1.7),float(std::sin(i*.11)*1.2)});
    for(int i=0;i<240;++i)advance(motion);
    Vec riceCenter{},foodCenter{};
    float radius=0;
    for(const auto& grain:motion.grains){
        require(grain.phase!=GrainPhase::gone,"Gentle stirring loses rice");
        Vec local=grain.pos-motion.pan;
        riceCenter=riceCenter+local;radius+=local.length();
    }
    for(int i=0;i<24;++i){
        const auto* grain=motion.toppingParticle(i);
        require(grain && grain->phase!=GrainPhase::gone,"Gentle stirring loses ingredients");
        foodCenter=foodCenter+grain->pos-motion.pan;
    }
    require((riceCenter*(1.f/grainCount)).length()<6,"Rice pile remains pinned to one side");
    require((foodCenter*(1.f/24)).length()<6,"Ingredients remain pinned to one side");
    require(radius/grainCount>10 && radius/grainCount<35,"Grounded food collapses or spreads across the wall");
}

void checkFollowDuringFlight(bool withIngredients){
    Motion motion;
    if(withIngredients){
        PortionBag portions{};portions[egg]=16;portions[sausage]=8;motion.restorePot(portions);
    }
    for(int i=0;i<10;++i)advance(motion,{10,0},.04f);
    advance(motion,{-36,0},.025f);
    for(int i=0;i<20 && motion.grains[0].phase!=GrainPhase::airborne;++i)advance(motion);
    require(motion.grains[0].phase==GrainPhase::airborne,"Flight follow fixture did not take off");
    Motion still=motion;
    const Vec before=motion.pan;
    advance(motion,{3,1});advance(still);
    require((motion.pan-before-Vec{3,1}*.18f).length()<.001f,"Mouse follow is suspended until the catch");
    require((motion.project(motion.grains[0])-still.project(still.grains[0])).length()<.01f,
            "Moving the pan drags food already in the air");
    for(int i=0;i<5;++i)advance(motion,{-2,0});
    const Vec held=motion.pan;
    int catches=0;
    for(int i=0;i<100;++i)if(advance(motion))++catches;
    require(catches==1,"Mouse following interrupts the catch");
    require((motion.pan-held).length()<.001f,"Mouse movement is applied late after the catch");
}

void checkUniformStirDoesNotToss(){
    for(Vec direction:{Vec{1,0},Vec{0,1},Vec{.7071068f,.7071068f}}){
        for(float speed:{300.f,650.f,900.f,1200.f}){
            Motion motion;
            int frame=0;
            for(int cycle=0;cycle<4;++cycle)for(float sign:{1.f,-1.f}){
                for(int i=0;i<12;++i){
                    // Uneven frame intervals represent sampling at a constant
                    // physical speed rather than constant distance per frame.
                    const float dt=frame++%3==0?1.f/40:1.f/75;
                    require(!advance(motion,direction*(sign*speed*dt),dt),"Uniform stirring completes an accidental toss");
                    require(grounded(motion.grains[0]),"Uniform back-and-forth triggers a toss");
                }
            }
            for(int i=0;i<10;++i)advance(motion,direction*10,.04f);
            advance(motion,direction*(-36),.025f);
            require(motion.grains[0].phase==GrainPhase::climbing,
                    "Intentional flick fails after rejected uniform stirring");
        }
    }
    Motion similarSpeed;
    for(int i=0;i<12;++i)advance(similarSpeed,{700.f/60,0});
    for(int i=0;i<8;++i){
        advance(similarSpeed,{-900.f/60,0});
        require(grounded(similarSpeed.grains[0]),"Small speed differences count as a deliberate flick");
    }
    Motion recentlyFaster;
    for(int i=0;i<10;++i)advance(recentlyFaster,{10,0},.04f);
    for(int i=0;i<8;++i)advance(recentlyFaster,{900.f/60,0});
    for(int i=0;i<8;++i){
        advance(recentlyFaster,{-900.f/60,0});
        require(grounded(recentlyFaster.grains[0]),
                "Old slow movement dilutes the speed of the latest uniform strokes");
    }
    Motion pausedTurn;
    for(int i=0;i<12;++i)advance(pausedTurn,{900.f/60,0});
    for(int i=0;i<40;++i)advance(pausedTurn);
    for(int i=0;i<8;++i){
        advance(pausedTurn,{-900.f/60,0});
        require(grounded(pausedTurn.grains[0]),"A pause makes a uniform return look accelerated");
    }
}

int main(){
    checkHeavyStapleContinuity();
    checkFlatPilesAndBoxing();checkRibbonBending();
    checkHeavyTowerSway();
    checkFreshAndCookedMotion();checkHeavyHeight();checkLongIngredientStream();
    checkUniformStirDoesNotToss();
    checkFollowDuringFlight(false);checkFollowDuringFlight(true);
    checkPileAfterGentleStir();
    for(Vec axis:{Vec{1,0},Vec{-1,0},Vec{0,1},Vec{0,-1}}){
        checkGravityAfterRest(false,axis);checkGravityAfterRest(true,axis);
    }
    checkNormalFollow();
    checkWallLanding(false);
    checkWallLanding(true);
    for(Vec axis:{Vec{1,0},Vec{-1,0},Vec{0,1},Vec{0,-1}})checkSendAndToss(axis);
    checkHeavyFinish();
    std::puts("Landing, input, flight, pot motion and heavy finish checks passed.");
}
