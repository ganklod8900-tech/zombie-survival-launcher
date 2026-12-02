// Personal scenery streams around the same deterministic world coordinates for
// all players. A per-player cap leaves room for underground raid interiors.
#define WASTE_OBJECTS 108
new WasteObjects[MAX_PLAYERS][WASTE_OBJECTS],WasteCount[MAX_PLAYERS],WasteCell[MAX_PLAYERS];

stock ClearWasteland(playerid) {
    for(new i;i<WasteCount[playerid];i++) if(IsValidPlayerObject(playerid,WasteObjects[playerid][i])) DestroyPlayerObject(playerid,WasteObjects[playerid][i]);
    WasteCount[playerid]=0;WasteCell[playerid]=-1;
}

stock WasteProp(playerid,model,Float:x,Float:y,Float:offset,Float:angle,Float:draw=260.0) {
    if(WasteCount[playerid]>=WASTE_OBJECTS) return 0;
    new Float:z;
    if(!TerrainWalkable(x,y,z) || CampPerimeter(x,y,73.0)>=0 || WorldRefugeAt(x,y,z+0.9,50.0)>=0 ||
       !RoadSceneryClear(x,y,z,model==1238 ? 3.0:5.5)) return 0;
    new object=CreatePlayerObject(playerid,model,x,y,z+offset,0.0,0.0,angle,draw);
    if(!IsValidPlayerObject(playerid,object)) return 0;
    WasteObjects[playerid][WasteCount[playerid]++]=object;
    return 1;
}

#include "street_scenes.inc"

stock WasteSet(playerid,Float:x,Float:y,Float:angle,kind,bool:major=false) {
    new Float:z;
    if(!TerrainWalkable(x,y,z) || CampPerimeter(x,y,76.0)>=0) return 0;
    // Along and across cues keep the centre of a through-route clear.
    new Float:dx=floatsin(angle,degrees),Float:dy=floatcos(angle,degrees);
    new Float:lx=x+dy*13.0,Float:ly=y-dx*13.0;
    new Float:rx=x-dy*15.0,Float:ry=y+dx*15.0;
    switch(kind) {
        case 0: {
            WasteProp(playerid,1459,lx,ly,0.6,angle);
            WasteProp(playerid,1459,rx,ry,0.6,angle);
            WasteProp(playerid,3594,lx+dx*6.0,ly+dy*6.0,0.7,angle+20.0);
            WasteProp(playerid,1238,rx+dx*3.0,ry+dy*3.0,0.5,angle);
            if(major) {
                WasteProp(playerid,3243,lx-dx*8.0,ly-dy*8.0,0.0,angle);
                WasteProp(playerid,964,rx-dx*6.0,ry-dy*6.0,0.0,angle);
            }
        }
        case 1: {
            WasteProp(playerid,3243,lx,ly,0.0,angle);
            WasteProp(playerid,1432,lx+dx*5.0,ly+dy*5.0,0.0,angle);
            WasteProp(playerid,1271,rx,ry,0.4,angle);
            WasteProp(playerid,1370,rx+dx*4.0,ry+dy*4.0,0.5,angle);
            if(major) {
                WasteProp(playerid,2068,lx-dx*8.0,ly-dy*8.0,2.7,angle);
                WasteProp(playerid,12957,rx-dx*6.0,ry-dy*6.0,0.5,angle);
            }
        }
        case 2: {
            WasteProp(playerid,964,lx,ly,0.0,angle+12.0);
            WasteProp(playerid,1271,lx+dx*2.0,ly+dy*2.0,0.4,angle);
            WasteProp(playerid,1370,rx,ry,0.5,angle);
            WasteProp(playerid,3594,rx+dx*7.0,ry+dy*7.0,0.7,angle+30.0);
            if(major) {
                WasteProp(playerid,3577,lx-dx*5.0,ly-dy*5.0,0.7,angle);
                WasteProp(playerid,1459,rx-dx*5.0,ry-dy*5.0,0.6,angle);
            }
        }
        case 3: {
            WasteProp(playerid,837,lx,ly,0.25,angle+25.0);
            WasteProp(playerid,839,rx,ry,0.35,angle-30.0);
            WasteProp(playerid,1432,lx+dx*6.0,ly+dy*6.0,0.0,angle);
            WasteProp(playerid,1271,rx-dx*5.0,ry-dy*5.0,0.35,angle);
            if(major) WasteProp(playerid,3243,lx-dx*8.0,ly-dy*8.0,0.0,angle);
        }
        default: {
            WasteProp(playerid,3265,lx,ly,0.0,angle);
            WasteProp(playerid,964,rx,ry,0.0,angle);
            WasteProp(playerid,1459,lx+dx*7.0,ly+dy*7.0,0.6,angle);
            WasteProp(playerid,1459,rx-dx*7.0,ry-dy*7.0,0.6,angle);
            if(major) {
                WasteProp(playerid,3243,rx+dx*9.0,ry+dy*9.0,0.0,angle);
                WasteProp(playerid,12957,lx-dx*8.0,ly-dy*8.0,0.5,angle);
            }
        }
    }
    if(major) {
        // The next stretch has a secondary encounter with a different silhouette.
        WasteProp(playerid,1459,rx+dx*21.0,ry+dy*21.0,0.7,angle+66.0);
        WasteProp(playerid,1271,rx+dx*23.0,ry+dy*23.0,0.4,angle);
        WasteProp(playerid,1370,lx-dx*17.0,ly-dy*17.0,0.5,angle);
    }
    return 1;
}

stock WasteRegional(p,site) {
    new Float:x=WorldLocation[site][0],Float:y=WorldLocation[site][1],Float:angle=WorldLocation[site][2];
    if(site>=48 && site<=53) {
        // Port yards leave the road centre and both ends of the loading area clear.
        new Float:dx=floatsin(angle,degrees),Float:dy=floatcos(angle,degrees);
        new Float:sx=x+dy*22.0,Float:sy=y-dx*22.0;
        new model=site==48?3577:site==49||site==53?937:site==51?3243:1459;
        WasteProp(p,model,sx,sy,0.65,angle);
        WasteProp(p,964,sx+dx*6.0,sy+dy*6.0,0.1,angle);
        WasteProp(p,1238,x-dy*9.0+dx*8.0,y+dx*9.0+dy*8.0,0.4,angle);
        WasteProp(p,1238,x-dy*9.0-dx*8.0,y+dx*9.0-dy*8.0,0.4,angle);
        if(site==48 || site==49 || site==53) WasteProp(p,1294,sx-dx*9.0,sy-dy*9.0,0.0,angle);
        return 1;
    }
    new kind=floatround(WorldLocation[site][3]),region=RegionAt(x,y);
    WasteSet(p,x,y,angle,kind,kind==1 || kind==2 || kind==4);
    if(site>=54) {
        new model=region==REGION_LS?2146:region==REGION_LV?1370:region==REGION_DESERT?3265:1442;
        WasteProp(p,model,x+25.0,y-14.0,0.1,angle);
    }
    return 1;
}

stock TickWasteland(playerid,bool:force=false) {
    if(!Auth[playerid] || !Spawned[playerid]) return 0;
    if(GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0) {
        if(WasteCell[playerid]!=-1) ClearWasteland(playerid);
        return 0;
    }
    new Float:x,Float:y,Float:z;GetPlayerPos(playerid,x,y,z);
    new cx=floatround((x+3000.0)/144.0,floatround_floor),cy=floatround((y+3000.0)/144.0,floatround_floor),cell=cx+cy*43;
    if(!force && WasteCell[playerid]==cell) return 1;
    ClearWasteland(playerid);WasteCell[playerid]=cell;
    StreamStreetScenes(playerid,x,y,z);
    // Forest detail appears close to the route. Simple distant fir groups
    // provide a skyline around the same authored clearings.
    if(RegionAt(x,y)==REGION_RURAL && x< -1200.0) {
        for(new dy=-1;dy<=1;dy++) for(new dx=-1;dx<=1;dx++) {
            new Float:tx=float((cx+dx)*144-2928+((cx+dy)*19)%28);
            new Float:ty=float((cy+dy)*144-2928+((cy+dx)*31)%32);
            new model=dx==0&&dy==0 ? 654:779;
            WasteProp(playerid,model,tx,ty,0.0,0.0,dx==0&&dy==0 ? 115.0:315.0);
            if(dx==0 || dy==0) WasteProp(playerid,685,tx+11.0,ty-8.0,0.0,36.0,125.0);
        }
    }
    for(new s;s<sizeof WorldLocation;s++) {
        new Float:sx=WorldLocation[s][0],Float:sy=WorldLocation[s][1],Float:dx=sx-x,Float:dy=sy-y;
        if(dx*dx+dy*dy<410.0*410.0) WasteRegional(playerid,s);
    }
    // A centred neighbourhood continues between the authored sites, including on
    // both sides of a cell boundary. Reject water and severe slopes per prop.
    for(new dy=-2;dy<=2 && WasteCount[playerid]<WASTE_OBJECTS;dy++) for(new dx=-2;dx<=2;dx++) {
        new a=cx+dx,b=cy+dy;
        if(a<0 || a>=42 || b<0 || b>=42) continue;
        new sign=(a+b)%2 ? 1:-1;
        new Float:sx=-3000.0+float(a)*144.0+72.0+float(sign*((a*17+b*7)%31));
        new Float:sy=-3000.0+float(b)*144.0+72.0+float(sign*((b*13+a*3)%37));
        new bool:nearSite=false;
        for(new s;s<sizeof WorldLocation;s++) {
            new Float:rx=sx-WorldLocation[s][0],Float:ry=sy-WorldLocation[s][1];
            if(rx*rx+ry*ry<68.0*68.0) {nearSite=true;break;}
        }
        if(nearSite) continue;
        new angle=(a*47+b*29)%360;
        WasteProp(playerid,1271,sx,sy,0.4,float(angle));
        WasteProp(playerid,(a+b)%2 ? 837:1370,sx+8.0,sy+5.0,0.45,float(angle));
    }
    return 1;
}

stock LoadWastelandLandmarks() {
    for(new s;s<10;s++) {
        new Float:x=Sites[s][0],Float:y=Sites[s][1],Float:z;
        if(!TerrainWalkable(x,y,z)) continue;
        CreateObject(1459,x-6.0,y-5.0,z+0.7,0.0,0.0,20.0,200.0);
        CreateObject(964,x+5.0,y+5.0,z+0.1,0.0,0.0,0.0,200.0);
        CreateObject(1271,x+7.0,y+5.0,z+0.4,0.0,0.0,0.0,200.0);
        new label[160];format(label,sizeof label,"Карантинный сектор %02d\nТочка припасов",s+1);
        RussianLabel(label,0xD8B57AFF,x,y-4.0,z+2.0,45.0,0);
    }
    SetServerRule("coop_world","San Andreas / quarantine sectors");
    return 1;
}
