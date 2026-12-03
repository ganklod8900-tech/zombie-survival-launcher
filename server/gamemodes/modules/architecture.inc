#define ARCH_SLOTS 8
#define ARCH_MAP_PAGE 79

enum E_ARCH_SITE { ArchStreet, ArchModel, Float:ArchSide, Float:ArchAlong, Float:ArchScale };
new const ArchitectureSites[][E_ARCH_SITE]={
    {0,7,29.0,-9.0,1.0},{1,1,-34.0,12.0,1.0},{2,1,29.0,15.0,1.1},
    {20,7,-34.0,-14.0,1.0},{21,1,33.0,24.0,1.1},
    {6,2,40.0,-35.0,1.35},{7,2,-50.0,23.0,1.2},{8,8,37.0,10.0,1.1},
    {22,2,-39.0,-30.0,1.4},{23,8,30.0,22.0,1.1},
    {9,3,37.0,30.0,1.4},{10,3,-42.0,8.0,1.36},{11,3,42.0,25.0,1.1},
    {24,8,-35.0,25.0,1.35},{25,3,39.0,-25.0,1.35},
    {13,5,-42.0,36.0,1.4},{14,5,33.0,19.0,1.35},{15,5,40.0,-24.0,1.3},
    {26,5,-42.0,44.0,1.4},{27,5,40.0,-20.0,1.2},
    {16,6,-30.0,13.0,1.16},{17,4,37.0,-24.0,1.35},{18,4,-37.0,31.0,1.1},
    {19,6,-42.0,19.0,1.45},{28,6,30.0,28.0,1.25},{29,4,-36.0,-23.0,1.3}
};
new bool:ArchitectureValid[sizeof ArchitectureSites],Float:ArchitecturePos[sizeof ArchitectureSites][3];
new PlayerText:ArchitectureText[MAX_PLAYERS];
new bool:ArchitectureActive[MAX_PLAYERS],ArchitectureLast[MAX_PLAYERS][380];
new const ArchitectureRoute[5][3]={{0,1,2},{6,7,8},{9,10,11},{13,14,15},{17,18,19}};
new const ArchitectureRouteName[][]={"Гроув","Доки Сан-Фиерро","Вегас","Пустынное шоссе","Дорога к Энджел-Пайн"};

new ArchitectureTour[MAX_PLAYERS],ArchitectureTourLeg[MAX_PLAYERS];

stock bool:MarkArchitectureLeg(p,region,start) {
    if(region<0 || region>=sizeof ArchitectureRoute || World[p]!=0 || Inside[p]!=0) return false;
    for(new leg=start;leg<sizeof ArchitectureRoute[];leg++) {
        new s=ArchitectureRoute[region][leg],Float:z;
        if(!StreetSceneGround(s,z) || !FieldWaypoint(p,StreetScene[s][StreetX],StreetScene[s][StreetY],z+0.9,9.0,ArchitectureRouteName[region])) continue;
        ArchitectureTour[p]=region+1;ArchitectureTourLeg[p]=leg;
        return true;
    }
    return false;
}
stock bool:AdvanceArchitectureTour(p) {
    if(ArchitectureTour[p]<=0 || !FieldWaypointActive[p]) return false;
    new region=ArchitectureTour[p]-1,leg=ArchitectureTourLeg[p],s=ArchitectureRoute[region][leg];
    if(World[p]!=0 || Inside[p]!=0 || DownUntil[p] ||
       floatabs(FieldWaypointPos[p][0]-StreetScene[s][StreetX])>0.1 ||
       floatabs(FieldWaypointPos[p][1]-StreetScene[s][StreetY])>0.1) {
        ArchitectureTour[p]=0;
        return false;
    }
    if(!IsPlayerInRangeOfPoint(p,10.0,FieldWaypointPos[p][0],FieldWaypointPos[p][1],FieldWaypointPos[p][2])) return false;
    if(MarkArchitectureLeg(p,region,leg+1)) HudNotice(p,"Следующий участок маршрута отмечен.");
    else {
        ArchitectureTour[p]=0;
        FieldWaypointClear(p);
        HudNotice(p,"Маршрут завершён.");
    }
    return true;
}

stock LoadArchitecture() {
    for(new i;i<sizeof ArchitectureSites;i++) {
        new s=ArchitectureSites[i][ArchStreet],Float:z;
        if(!StreetSceneGround(s,z)) continue;
        new Float:a=StreetScene[s][StreetHeading],Float:dx=floatsin(a,degrees),Float:dy=floatcos(a,degrees);
        for(new trial;trial<5;trial++) {
            new Float:side=ArchitectureSites[i][ArchSide]*(trial<3 ? 1.0:-1.0);
            new Float:along=ArchitectureSites[i][ArchAlong]+float(trial%3)*9.0;
            new Float:x=StreetScene[s][StreetX]+dy*side+dx*along,Float:y=StreetScene[s][StreetY]-dx*side+dy*along,Float:ground;
            if(!TerrainWalkable(x,y,ground) || floatabs(z-ground)>8.5 || CampBoundaryXY(x,y)>=0 ||
               !RoadSceneryClear(x,y,ground,13.0)) continue;
            ArchitectureValid[i]=true;
            ArchitecturePos[i][0]=x;ArchitecturePos[i][1]=y;ArchitecturePos[i][2]=ground;
            break;
        }
    }
}
stock ResetArchitecturePlayer(p) {
    if(ArchitectureActive[p] && IsValidPlayerTextDraw(p,ArchitectureText[p])) PlayerTextDrawDestroy(p,ArchitectureText[p]);
    ArchitectureActive[p]=false;ArchitectureLast[p][0]=0;
}
stock ArchitectureRoom(p,&power) {
    new raid=RaidCurrent(p);
    power=0;
    if(WVehicle[p]) {power=!GridOff && WorkshopPower(WBase[p]);return 5;}
    if(raid>=0) {power=!GridOff;return raid+1;}
    return 0;
}
stock ArchitectureSignal(p,text[],size) {
    new power,room=ArchitectureRoom(p,power);
    format(text,size,"!ZSA!%d,%d;",room,power);
    if(room==5) {
        new Float:x,Float:y,Float:z, line[52];
        if(IsValidVehicle(WClone[p]) && GetVehiclePos(WClone[p],x,y,z)) {
            format(line,sizeof line,"8,%d,%d,%d,0,10;",floatround(x*10),floatround(y*10),floatround(z*100));
            strcat(text,line,size);
        }
        return 0;
    }
    if(room || World[p]!=0 || Inside[p]!=0) return 0;
    new bool:used[sizeof ArchitectureSites],total;
    for(new n;n<ARCH_SLOTS;n++) {
        new best=-1,Float:dist=310.0*310.0;
        for(new i;i<sizeof ArchitectureSites;i++) if(ArchitectureValid[i] && !used[i]) {
            new Float:dx=ArchitecturePos[i][0]-PX[p],Float:dy=ArchitecturePos[i][1]-PY[p],Float:d=dx*dx+dy*dy;
            if(d<dist && floatabs(ArchitecturePos[i][2]-PZ[p])<34.0) {dist=d;best=i;}
        }
        if(best<0) break;
        used[best]=true;
        new line[48],s=ArchitectureSites[best][ArchStreet];
        format(line,sizeof line,"%d,%d,%d,%d,%d,%d;",ArchitectureSites[best][ArchModel],
               floatround(ArchitecturePos[best][0]*10),floatround(ArchitecturePos[best][1]*10),
               floatround(ArchitecturePos[best][2]*100),
               floatround(StreetScene[s][StreetHeading])%360,floatround(ArchitectureSites[best][ArchScale]*10));
        if(strlen(text)+strlen(line)>=size) break;
        strcat(text,line,size);total++;
    }
    return total;
}
stock UpdateArchitecturePlayer(p) {
    if(!ArchitectureReady[p]) return 0;
    new packet[380];
    ArchitectureSignal(p,packet,sizeof packet);
    if(!strcmp(packet,ArchitectureLast[p])) return 1;
    if(!ArchitectureActive[p]) {
        ArchitectureText[p]=CreatePlayerTextDraw(p,1.0,3.0,"~n~");
        if(!IsValidPlayerTextDraw(p,ArchitectureText[p])) return 0;
        ArchitectureActive[p]=true;
        PlayerTextDrawFont(p,ArchitectureText[p],TEXT_DRAW_FONT_1);
        PlayerTextDrawColour(p,ArchitectureText[p],0x00000000);
        PlayerTextDrawSetOutline(p,ArchitectureText[p],0);
        PlayerTextDrawSetShadow(p,ArchitectureText[p],0);
    }
    PlayerTextDrawSetString(p,ArchitectureText[p],packet);
    PlayerTextDrawShow(p,ArchitectureText[p]);
    format(ArchitectureLast[p],sizeof ArchitectureLast[], "%s",packet);
    return 1;
}
