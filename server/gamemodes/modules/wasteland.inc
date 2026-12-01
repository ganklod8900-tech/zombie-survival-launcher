// Deterministic scenes throughout San Andreas, streamed independently per player.
// Four nearby 320m cells; 48 objects/player maximum, no global object exhaustion.
#define WASTE_OBJECTS 48
new WasteObjects[MAX_PLAYERS][WASTE_OBJECTS],WasteCount[MAX_PLAYERS],WasteCell[MAX_PLAYERS];
stock ClearWasteland(playerid) {
    for(new i;i<WasteCount[playerid];i++) if(IsValidPlayerObject(playerid,WasteObjects[playerid][i])) DestroyPlayerObject(playerid,WasteObjects[playerid][i]);
    WasteCount[playerid]=0;WasteCell[playerid]=-1;
}
stock WasteProp(playerid,model,Float:x,Float:y,Float:offset,Float:angle) {
    if(WasteCount[playerid]>=WASTE_OBJECTS) return 0;
    new Float:z;
    if(!TerrainWalkable(x,y,z) || CampPerimeter(x,y,85.0)>=0) return 0;
    new object=CreatePlayerObject(playerid,model,x,y,z+offset,0.0,0.0,angle,240.0);
    if(!IsValidPlayerObject(playerid,object)) return 0;
    WasteObjects[playerid][WasteCount[playerid]++]=object;
    return 1;
}
stock WasteScene(playerid,cx,cy) {
    if(cx<0 || cx>=19 || cy<0 || cy>=19) return 0;
    new Float:x=-2880.0+float(cx)*320.0,Float:y=-2880.0+float(cy)*320.0,Float:z;
    if(!TerrainWalkable(x,y,z) || CampPerimeter(x,y,110.0)>=0) return 0;
    new kind=(cx*17+cy*31)%4;
    // Ruined roadblock, abandoned cargo, field quarantine or forest remains.
    WasteProp(playerid,3594,x,y,0.7,float((cx*47+cy*29)%360));
    WasteProp(playerid,12957,x+8.0,y+7.0,0.5,40.0);
    WasteProp(playerid,1459,x-6.0,y-5.0,0.7,15.0);
    WasteProp(playerid,1459,x+7.0,y-6.0,0.7,165.0);
    WasteProp(playerid,1271,x+3.0,y+3.0,0.4,25.0);
    WasteProp(playerid,1271,x+4.0,y+3.0,0.4,0.0);
    WasteProp(playerid,1370,x-4.0,y+5.0,0.5,0.0);
    WasteProp(playerid,kind==2 ? 3265:839,x-9.0,y+9.0,kind==2 ? 0.0:0.4,90.0);
    if(kind==0 || kind==2) {
        WasteProp(playerid,964,x-5.0,y+3.0,0.2,12.0);
        WasteProp(playerid,1459,x+13.0,y+2.0,0.7,95.0);
        WasteProp(playerid,1459,x-13.0,y+1.0,0.7,85.0);
    }
    else {WasteProp(playerid,837,x+12.0,y-2.0,0.2,45.0);WasteProp(playerid,839,x-12.0,y-4.0,0.3,110.0);}
    return 1;
}
stock TickWasteland(playerid,bool:force=false) {
    if(!Auth[playerid] || !Spawned[playerid]) return 0;
    if(GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0) {
        if(WasteCount[playerid]) ClearWasteland(playerid);
        return 0;
    }
    new Float:x,Float:y,Float:z;GetPlayerPos(playerid,x,y,z);
    new cx=floatround((x+2880.0)/320.0,floatround_floor),cy=floatround((y+2880.0)/320.0,floatround_floor),cell=cx+cy*20;
    if(!force && WasteCell[playerid]==cell) return 1;
    ClearWasteland(playerid);WasteCell[playerid]=cell;
    for(new dx;dx<2;dx++) for(new dy;dy<2;dy++) WasteScene(playerid,cx+dx,cy+dy);
    return 1;
}
stock LoadWastelandLandmarks() {
    // Bespoke quarantine scenes at all ten expedition destinations.
    for(new s;s<10;s++) {
        new Float:x=Sites[s][0],Float:y=Sites[s][1],Float:z;
        if(!TerrainWalkable(x,y,z)) continue;
        CreateObject(1459,x-6.0,y-5.0,z+0.7,0.0,0.0,20.0,200.0);
        CreateObject(1459,x+6.0,y-5.0,z+0.7,0.0,0.0,160.0,200.0);
        CreateObject(3594,x+10.0,y,z+0.7,0.0,0.0,float(s*37),200.0);
        CreateObject(1271,x-4.0,y+4.0,z+0.4,0.0,0.0,0.0,200.0);
        CreateObject(964,x+4.0,y+4.0,z+0.1,0.0,0.0,0.0,200.0);
        CreateObject(1370,x-8.0,y+2.0,z+0.5,0.0,0.0,0.0,200.0);
        new label[100];format(label,sizeof label,"QUARANTINE SECTOR %02d\nSUPPLY SEARCH AREA",s+1);
        Create3DTextLabel(label,0xD8B57AFF,x,y-4.0,z+2.0,30.0,0);
    }
    SetServerRule("coop_world","Wasteland / all regions");
    return 1;
}
