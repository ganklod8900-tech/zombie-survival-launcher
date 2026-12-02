// Supply caches make the new roadside scenes playable, with one shared cooldown.
new const RoadCacheNames[][]={"Карантинный пост","Место эвакуации","Брошенный склад","Придорожный лагерь","Военный пост"};
new bool:RoadCacheActive[sizeof WorldLocation];
new Float:RoadCachePos[sizeof WorldLocation][3];

stock RoadRegion(site,name[],size) {
    return format(name,size,"%s",RegionNames[RegionAt(WorldLocation[site][0],WorldLocation[site][1])]);
}
stock RoadCacheLoot(site) {
    new const loot[][5]={
        {1,6,10,9,0},{10,2,1,0,2},{6,7,8,6,4},{0,1,5,0,4},{7,6,4,10,8}
    };
    new const regional[][4]={{2,10,9,1},{7,8,6,4},{2,7,3,10},{4,4,7,1},{0,1,5,9}};
    if(!random(3)) return regional[RegionAt(WorldLocation[site][0],WorldLocation[site][1])][random(4)];
    return loot[floatround(WorldLocation[site][3])][random(5)];
}
stock RoadCacheDelay(site) {
    new q[150];format(q,sizeof q,"SELECT ready FROM roadside_caches WHERE id=%d;",site);
    new seconds=Scalar(q)-gettime();
    return seconds>0?seconds:0;
}
stock bool:RoadCacheKnown(p,site) {
    new q[170];format(q,sizeof q,"SELECT count(*) FROM field_discovery WHERE account=%d AND site=%d;",Account[p],site);
    return Scalar(q)==1;
}
stock bool:LoadRoadCaches() {
    for(new i;i<sizeof WorldLocation;i++) {
        new Float:a=WorldLocation[i][2],Float:x=WorldLocation[i][0]+floatcos(a,degrees)*19.0;
        new Float:y=WorldLocation[i][1]-floatsin(a,degrees)*19.0, Float:z,Float:base;
        if(!TerrainHeight(WorldLocation[i][0],WorldLocation[i][1],base) || !TerrainWalkable(x,y,z) ||
            floatabs(z-base)>5.0 || CampPerimeter(x,y,65.0)>=0) continue;
        new q[140];format(q,sizeof q,"INSERT OR IGNORE INTO roadside_caches(id) VALUES(%d);",i);
        if(!SQL(q)) return false;
        RoadCacheActive[i]=true;
        RoadCachePos[i][0]=x;RoadCachePos[i][1]=y;RoadCachePos[i][2]=z+0.7;
        CreateObject(964,x,y,z+0.12,0.0,0.0,a,185.0);
        new label[150],name[105];
        if(!RegionSiteName(i,name,sizeof name)) format(name,sizeof name,"%s",RoadCacheNames[floatround(WorldLocation[i][3])]);
        format(label,sizeof label,"%s\nПрипасы · Alt",name);
        RussianLabel(label,0xD3BD92FF,x,y,z+1.2,33.0,0);
    }
    return true;
}
stock bool:TakeRoadCache(p,i) {
    if(i<0 || i>=sizeof WorldLocation || !RoadCacheActive[i] || DownUntil[p] ||
        GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0 ||
        !IsPlayerInRangeOfPoint(p,3.6,RoadCachePos[i][0],RoadCachePos[i][1],RoadCachePos[i][2]) || !BeginPlayer(p)) return false;
    new now=gettime(),q[210];
    format(q,sizeof q,"UPDATE roadside_caches SET ready=%d WHERE id=%d AND ready<=%d;",now+360,i,now);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    new item=RoadCacheLoot(i);
    if(!Grant(p,item,1)) return Rollback();
    new bonus=FieldIncidentBonus(p,i,item);
    if(bonus<0 || !ModStageFinding(p,i) || !StageXP(p,0,3) || !FieldStageCache(p,i) || !CommitPlayer(p,"roadside_search")) return Rollback();
    AcceptXP(p,0,3);
    new text[160];format(text,sizeof text,bonus?"В ящике найдено: %s и припасы с места события.":"В ящике найдено: %s.",ItemLabels[item]);
    ModAppendFinding(p,text,sizeof text);
    HudNotice(p,text);
    return true;
}

stock RoadCacheNearest(Float:x,Float:y,const bool:excluded[],Float:range) {
    new slot=-1,Float:best=range*range;
    for(new i;i<sizeof WorldLocation;i++) if(RoadCacheActive[i] && !excluded[i]) {
        new Float:dx=RoadCachePos[i][0]-x,Float:dy=RoadCachePos[i][1]-y,Float:dist=dx*dx+dy*dy;
        if(dist<best) {best=dist;slot=i;}
    }
    return slot;
}
stock RoadCacheMarks(p) {
    new bool:used[sizeof WorldLocation],Float:x,Float:y,Float:z;
    GetPlayerPos(p,x,y,z);
    for(new m;m<4;m++) {
        new slot=(GetPlayerVirtualWorld(p)==0 && GetPlayerInterior(p)==0) ? RoadCacheNearest(x,y,used,425.0):-1;
        if(slot<0) RemovePlayerMapIcon(p,82+m);
        else {
            used[slot]=true;
            SetPlayerMapIcon(p,82+m,RoadCachePos[slot][0],RoadCachePos[slot][1],RoadCachePos[slot][2],0,0xD6B978FF,MAPICON_LOCAL);
        }
    }
}
