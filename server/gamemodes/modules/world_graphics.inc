#define VFX_SLOTS 18
#define VFX_SHADOW 1
#define VFX_BEAM 2
#define VFX_WET 3
#define VFX_DUST 4
#define VFX_STEAM 5
#define VFX_SPARK 6
#define VFX_SMOKE 7
#define VFX_DIRT 8
#define VFX_LIGHT_CONE 9
#define VFX_LAMP_POOL 10
#define VFX_DAMP_ROAD 11
#define VFX_GROUND_FOG 12
#define VFX_SPRAY 13
#define VFX_DRIFT 14
#define VFX_PUDDLE 15
#define VFX_NEON 16
#define VFX_MIRAGE 17
#define VFX_REFLECTION 18

new PlayerText:VisualText[MAX_PLAYERS];
new bool:VisualReady[MAX_PLAYERS],VisualLast[MAX_PLAYERS][760];
new VisualCarIdentity[MAX_VEHICLES],VisualCarMask[MAX_VEHICLES],VisualCarObjects[MAX_VEHICLES][4];
new Float:VisualDirt[MAX_VEHICLES],VisualDustUntil[MAX_VEHICLES];
new VisualDryAt[5];

stock ResetVisualPlayer(p) {
    if(VisualReady[p] && IsValidPlayerTextDraw(p,VisualText[p])) PlayerTextDrawDestroy(p,VisualText[p]);
    VisualReady[p]=false;VisualLast[p][0]=0;
}
stock VisualCarClear(v) {
    for(new i;i<4;i++) {
        if(VisualCarIdentity[v] && IsValidObject(VisualCarObjects[v][i])) DestroyObject(VisualCarObjects[v][i]);
        VisualCarObjects[v][i]=INVALID_OBJECT_ID;
    }
    VisualCarIdentity[v]=0;VisualCarMask[v]=0;VisualDirt[v]=0.0;VisualDustUntil[v]=0;
}
stock bool:VisualBodySupported(model) {
    switch(model) {
        case 430,446,452,453,454,460,472,473,476,481,487,488,493,497,509,510,511,512,513,519,520,539,548,553,563,577,592,593,595:return false;
    }
    return true;
}
stock VisualCarPart(v,index,model,Float:x,Float:y,Float:z,Float:rotation) {
    new object=CreateObject(model,0.0,0.0,-95.0,0.0,0.0,0.0,105.0);
    if(!IsValidObject(object)) return 0;
    SetObjectNoCameraCol(object);
    if(!AttachObjectToVehicle(object,v,x,y,z,0.0,0.0,rotation)) {
        DestroyObject(object);return 0;
    }
    VisualCarObjects[v][index]=object;
    return 1;
}
stock VisualCarUpdate(v) {
    if(VisualCarIdentity[v]!=VehicleID[v]) VisualCarClear(v);
    if(!VehicleID[v] || VDead[v] || !IsValidVehicle(v) || !VisualBodySupported(VModel[v])) {
        VisualCarClear(v);return 0;
    }
    if(!VisualCarIdentity[v]) VisualCarIdentity[v]=VehicleID[v];
    new mask;
    if(ModEquipped(v,PART_RACK) || VMods[v][0]) mask|=1;
    if(ModEquipped(v,PART_FRONT) || VArmour[v]) mask|=2;
    if(ModEquipped(v,PART_LIGHT)) mask|=4;
    if(mask==VisualCarMask[v]) return 1;

    new Float:sx,Float:sy,Float:sz;
    if(!GetVehicleModelInfo(VModel[v],VEHICLE_MODEL_INFO_SIZE,sx,sy,sz) ||
        sy<2.0 || sy>9.0 || sz<0.5 || sz>4.0) return 0;
    for(new i;i<4;i++) if(VisualCarMask[v] && IsValidObject(VisualCarObjects[v][i])) {
        DestroyObject(VisualCarObjects[v][i]);VisualCarObjects[v][i]=INVALID_OBJECT_ID;
    }
    VisualCarMask[v]=mask;
    if(mask&1) VisualCarPart(v,0,1448,0.0,-sy*0.20,sz*0.49,90.0);
    if(mask&2) VisualCarPart(v,1,2040,0.0,sy*0.44,0.03,90.0);
    if(mask&4) {
        VisualCarPart(v,2,18641,-sx*0.27,sy*0.15,sz*0.51,90.0);
        VisualCarPart(v,3,18641,sx*0.27,sy*0.15,sz*0.51,90.0);
    }
    return 1;
}
stock bool:VisualRain(weather) {return weather==8 || weather==16;}
stock VisualTravel(v,region,Float:distance) {
    if(VisualCarIdentity[v]!=VehicleID[v]) {VisualCarClear(v);VisualCarIdentity[v]=VehicleID[v];}
    new bool:rough=region==REGION_RURAL || region==REGION_DESERT;
    if(rough) {
        VisualDirt[v]+=distance*0.0018;
        if(VisualDirt[v]>1.0) VisualDirt[v]=1.0;
        if(!VisualRain(BlackoutWeather(region,ClimateStep)) && distance>3.0) VisualDustUntil[v]=gettime()+2;
    } else if(VisualRain(BlackoutWeather(region,ClimateStep))) {
        VisualDirt[v]-=distance*0.003;
        if(VisualDirt[v]<0.0) VisualDirt[v]=0.0;
    }
    return 1;
}

stock bool:VisualInRange(Float:px,Float:py,Float:pz,Float:x,Float:y,Float:z,Float:radius) {
    new Float:dx=x-px,Float:dy=y-py;
    return dx*dx+dy*dy<radius*radius && floatabs(pz-z)<18.0;
}
stock bool:VisualAdd(text[],size,&count,kind,Float:x,Float:y,Float:z,Float:angle,Float:scale) {
    if(count>=VFX_SLOTS || floatabs(x)>=3000.0 || floatabs(y)>=3000.0 || z< -100.0 || z>1700.0 ||
        scale<0.2 || scale>27.0) return false;
    new line[44],heading=floatround(angle)%360;
    if(heading<0) heading+=360;
    format(line,sizeof line,"%d,%d,%d,%d,%d,%d;",kind,floatround(x*10),floatround(y*10),
        floatround(z*100),heading,floatround(scale*10));
    if(strlen(text)+strlen(line)>=size) return false;
    strcat(text,line,size);count++;return true;
}
stock bool:VisualSurface(Float:x,Float:y,Float:z,&Float:floor) {
    if(!TerrainWalkable(x,y,floor) || z<floor-0.5 || z>floor+3.3) return false;
    floor+=0.045;
    return true;
}
stock VisualWet(region,now) {
    if(VisualRain(BlackoutWeather(region,ClimateStep))) return 9;
    new const drySecondsPerLevel[]={33,43,27,18,38};
    new remaining=VisualDryAt[region]-now,span=drySecondsPerLevel[region];
    return remaining>0 ? min(9,(remaining+span-1)/span) : 0;
}
stock bool:VisualRoadPlane(Float:x,Float:y,Float:radius,&Float:floor) {
    if(!TerrainWalkable(x,y,floor)) return false;
    new Float:sample;
    for(new side=-1;side<=1;side+=2) {
        if(!TerrainHeight(x+float(side)*radius,y,sample) || floatabs(sample-floor)>0.42) return false;
        if(!TerrainHeight(x,y+float(side)*radius,sample) || floatabs(sample-floor)>0.42) return false;
    }
    floor+=0.09;
    return true;
}
stock VisualStreetEmit(p,text[],size,&count,region,wet,weather,hour) {
    new nearest[3]={-1,-1,-1},Float:distances[3]={12544.0,12544.0,12544.0};
    for(new s;s<sizeof StreetScene;s++) {
        new Float:dx=StreetScene[s][StreetX]-PX[p],Float:dy=StreetScene[s][StreetY]-PY[p],Float:d=dx*dx+dy*dy;
        for(new slot;slot<sizeof nearest;slot++) if(d<distances[slot]) {
            for(new move=sizeof nearest-1;move>slot;move--) {nearest[move]=nearest[move-1];distances[move]=distances[move-1];}
            nearest[slot]=s;distances[slot]=d;break;
        }
    }
    for(new i;i<sizeof nearest;i++) {
        new s=nearest[i];
        if(s<0) break;
        new Float:x=StreetScene[s][StreetX],Float:y=StreetScene[s][StreetY],Float:a=StreetScene[s][StreetHeading],Float:z;
        if(!StreetSceneGround(s,z) || floatabs(z-PZ[p])>12.0) continue;
        new Float:dx=floatsin(a,degrees),Float:dy=floatcos(a,degrees);
        new bool:night=BlackoutNight(hour);
        if(night && s%3!=2 && VisualRoadPlane(x,y,3.5,z))
            VisualAdd(text,size,count,VFX_LAMP_POOL,x,y,z,a,region==REGION_SF?5.0:5.8);
        if(wet && VisualRoadPlane(x,y,4.5,z)) {
            VisualAdd(text,size,count,VFX_DAMP_ROAD,x,y,z,a,6.0);
            new Float:sx=x-dy*3.6,Float:sy=y+dx*3.6;
            if(wet>=3 && VisualRoadPlane(sx,sy,2.5,z)) {
                VisualAdd(text,size,count,VFX_PUDDLE,sx,sy,z+0.02,a,2.45);
                if(StreetDetailedEffects[p] && night && s%3!=2 && i<2)
                    VisualAdd(text,size,count,VFX_REFLECTION,sx,sy,z+0.042,a,2.3);
            }
        }
        if(region==REGION_RURAL && hour<10 && (hour>=4 || weather==15) && i<2)
            VisualAdd(text,size,count,VFX_GROUND_FOG,x-dy*10.0,y+dx*10.0,z+0.62,a,7.0);
        if(region==REGION_DESERT && i<2)
            VisualAdd(text,size,count,VFX_DRIFT,x,y,z+0.45,a+20.0,6.5);
        if(StreetDetailedEffects[p] && i<2) {
            if(region==REGION_LV && night && s%3!=2) {
                new Float:edgeX=x+dy*10.4,Float:edgeY=y-dx*10.4,Float:floor;
                if(TerrainHeight(edgeX,edgeY,floor) && floatabs(floor-z)<1.8)
                    VisualAdd(text,size,count,VFX_NEON,edgeX,edgeY,floor+3.8,a,2.9);
            }
            if(region==REGION_DESERT && hour>=11 && hour<=17 && distances[i]>900.0)
                VisualAdd(text,size,count,VFX_MIRAGE,x,y,z+0.9,a,6.7);
        }
    }
}
stock VisualVehicleEmit(p,const v,text[],size,&count,wet) {
    new Float:x,Float:y,Float:z,Float:a,Float:floor,Float:cx,Float:cy,Float:cz;
    if(!GetVehiclePos(v,x,y,z) || !VisualInRange(PX[p],PY[p],PZ[p],x,y,z,55.0) ||
        !GetVehicleZAngle(v,a) || !GetVehicleModelInfo(VModel[v],VEHICLE_MODEL_INFO_SIZE,cx,cy,cz)) return 0;
    new Float:dx=-floatsin(a,degrees),Float:dy=floatcos(a,degrees);
    new engine,lights,alarm,doors,bonnet,boot,objective,mode=BlackoutHeadlamp[v];
    GetVehicleParamsEx(v,engine,lights,alarm,doors,bonnet,boot,objective);
    if(!mode && lights!=0 && engine==1 && BlackoutNight(GetWorldTime())) mode=1;
    if(!BlackoutLampWorks(v)) mode=0;
    if(VisualSurface(x,y,z,floor)) {
        VisualAdd(text,size,count,VFX_SHADOW,x,y,floor,a,cy*0.42);
        if(wet && mode) VisualAdd(text,size,count,VFX_WET,x+dx*4.5,y+dy*4.5,floor+0.02,a,4.0);
        new Float:vx,Float:vy,Float:vz;
        if(StreetEffectsReady[p] && wet && GetVehicleVelocity(v,vx,vy,vz) && vx*vx+vy*vy>0.025)
            VisualAdd(text,size,count,VFX_SPRAY,x-dx*cy*0.5,y-dy*cy*0.5,floor+0.18,a,2.1);
    }
    if(mode) {
        new Float:reach=mode==1?9.0:mode==2?15.0:19.0;
        VisualAdd(text,size,count,VFX_BEAM,x+dx*cy*0.45,y+dy*cy*0.45,z+(mode==3?cz*0.35:0.1),a,reach);
        new Float:previous=z;
        for(new sample=1;StreetEffectsReady[p] && sample<=2;sample++) {
            new Float:d=reach*(sample==1?0.40:0.76),Float:tx=x+dx*d,Float:ty=y+dy*d;
            if(!VisualRoadPlane(tx,ty,2.4,floor) || floatabs(floor-previous)>1.6 ||
               CampBlocksCrossing(x,y,tx,ty,floor+0.8)) break;
            previous=floor;
            VisualAdd(text,size,count,VFX_LAMP_POOL,tx,ty,floor,a,(sample==1?1.7:2.65));
        }
    }
    if(VisualDirt[v]>0.12 && IsVehicleStreamedIn(v,p))
        VisualAdd(text,size,count,VFX_DIRT,x,y,z-cz*0.21,a,cy*0.41);
    if(VisualDustUntil[v]>gettime())
        VisualAdd(text,size,count,VFX_DUST,x-dx*cy*0.55,y-dy*cy*0.55,z-0.3,a,1.0);
    if(engine==1 && VEngine[v]>0.0 && VEngine[v]<30.0)
        VisualAdd(text,size,count,VFX_STEAM,x+dx*cy*0.31,y+dy*cy*0.31,z+cz*0.25,a,1.1);
    return 1;
}
stock VisualCampEmit(p,text[],size,&count,wet) {
    for(new c;c<3;c++) {
        if(!VisualInRange(PX[p],PY[p],PZ[p],CampPos[c][0],CampPos[c][1],CampPos[c][2],135.0)) continue;
        new Float:x,Float:y,Float:z,Float:ground;
        if(BlackoutCircuit(c,GRID_GATE) && BlackoutNight(GetWorldTime())) {
            x=CampGateX[c];y=CampGateY[c];z=CampGateZ[c];
            VisualAdd(text,size,count,VFX_LIGHT_CONE,x,y+2.6,z+4.6,180.0,12.0);
            if(VisualRoadPlane(x,y-6.0,2.5,ground)) {
                if(StreetEffectsReady[p]) VisualAdd(text,size,count,VFX_LAMP_POOL,x,y-6.0,ground,180.0,8.4);
                if(wet) VisualAdd(text,size,count,VFX_WET,x,y-6.0,ground+0.025,180.0,4.0);
            }
        }
        if(BlackoutCircuit(c,GRID_PERIMETER) && GetObjectPos(BlackoutCamp[c][3],x,y,z) && BlackoutNight(GetWorldTime()))
            VisualAdd(text,size,count,VFX_LIGHT_CONE,x,y,z+2.3,270.0,13.0);
        if(BasePowered[c] && IsValidObject(GeneratorObject[c]) && GetObjectPos(GeneratorObject[c],x,y,z))
            VisualAdd(text,size,count,VFX_SMOKE,x,y,z+1.1,0.0,1.0);
        if(CampIntegrity[c]<50 && IsValidObject(GeneratorObject[c]))
            VisualAdd(text,size,count,VFX_SPARK,BlackoutPanel[c][0],BlackoutPanel[c][1],BlackoutPanel[c][2],0.0,0.54);
    }
    return 1;
}
stock VisualUpdatePlayer(p) {
    if(IsPlayerNPC(p)) return 0;
    if(World[p]!=0 || Inside[p]!=0 || WVehicle[p]) {ResetVisualPlayer(p);return 0;}
    new region=RegionAt(PX[p],PY[p]),weather=BlackoutWeather(region,ClimateStep),wet=VisualWet(region,gettime());
    new text[760],count;
    format(text,sizeof text,"!ZSV!%d;",wet);
    new v=GetPlayerVehicleID(p);
    if(v>0 && v<MAX_VEHICLES && VehicleID[v] && VisualBodySupported(VModel[v])) VisualVehicleEmit(p,v,text,sizeof text,count,wet);
    else {
        new Float:floor;
        if(VisualSurface(PX[p],PY[p],PZ[p],floor))
            VisualAdd(text,sizeof text,count,VFX_SHADOW,PX[p],PY[p],floor,PA[p],0.64);
        if(FieldLight[p]) VisualAdd(text,sizeof text,count,VFX_BEAM,PX[p],PY[p],PZ[p]+0.26,PA[p],6.2);
    }
    VisualCampEmit(p,text,sizeof text,count,wet);
    if(StreetEffectsReady[p]) VisualStreetEmit(p,text,sizeof text,count,region,wet,weather,GetWorldTime());
    for(new other=1;other<MAX_VEHICLES && count<VFX_SLOTS-2;other++) {
        if(other==v || !VehicleID[other] || VDead[other] || !VisualBodySupported(VModel[other]) || !IsVehicleStreamedIn(other,p)) continue;
        VisualVehicleEmit(p,other,text,sizeof text,count,wet);
    }
    for(new slot;slot<ZCOUNT && count<VFX_SLOTS;slot++) {
        new npc=Zombie[slot],Float:x,Float:y,Float:z,Float:floor;
        if(!NPC_IsValid(npc) || !NPC_IsStreamedIn(npc,p) || !NPC_GetPos(npc,x,y,z) ||
            !VisualInRange(PX[p],PY[p],PZ[p],x,y,z,19.0) || !VisualSurface(x,y,z,floor)) continue;
        VisualAdd(text,sizeof text,count,VFX_SHADOW,x,y,floor,0.0,ZKind[slot]==3?0.92:0.48);
    }
    if(!strcmp(text,VisualLast[p])) return 1;
    if(!VisualReady[p]) {
        VisualText[p]=CreatePlayerTextDraw(p,1.0,1.0,"~n~");
        if(!IsValidPlayerTextDraw(p,VisualText[p])) return 0;
        VisualReady[p]=true;
        PlayerTextDrawFont(p,VisualText[p],TEXT_DRAW_FONT_1);
        PlayerTextDrawColour(p,VisualText[p],0x00000000);
        PlayerTextDrawSetOutline(p,VisualText[p],0);
        PlayerTextDrawSetShadow(p,VisualText[p],0);
    }
    PlayerTextDrawSetString(p,VisualText[p],text);
    PlayerTextDrawShow(p,VisualText[p]);
    format(VisualLast[p],sizeof VisualLast[], "%s",text);
    return 1;
}
stock VisualTick() {
    new const drying[]={297,387,243,162,342};
    for(new region;region<sizeof VisualDryAt;region++) if(VisualRain(BlackoutWeather(region,ClimateStep))) VisualDryAt[region]=gettime()+drying[region];
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] || VisualCarIdentity[v]) VisualCarUpdate(v);
}
forward VisualPulse();
public VisualPulse() {
    if(!Healthy) return 0;
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && !IsPlayerNPC(p)) {
        if(!WVehicle[p]) Capture(p);
        VisualUpdatePlayer(p);
        UpdateArchitecturePlayer(p);
    }
    return 1;
}
