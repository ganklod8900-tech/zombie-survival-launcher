// Fortified rectangular compounds with one staffed southern entrance.
new CampGateObject[CAMP_COUNT],CampGateUntil[CAMP_COUNT],CampExitObject[CAMP_COUNT],CampExitUntil[CAMP_COUNT];
new Float:CampExitZ[CAMP_COUNT];
new Float:CampGateX[CAMP_COUNT],Float:CampGateY[CAMP_COUNT],Float:CampGateZ[CAMP_COUNT];
new GateRequest[MAX_PLAYERS],GateReady[MAX_PLAYERS],GateHintAfter[MAX_PLAYERS];
new GatePrevious[MAX_PLAYERS],bool:GateTracked[MAX_PLAYERS],Float:GatePreviousPos[MAX_PLAYERS][3];

stock CampBoundaryReset(p) {
    GateTracked[p]=false;
    GateRequest[p]=0;
    GateReady[p]=0;
}
stock CampBoundaryXY(Float:x,Float:y) {
    for(new c;c<CAMP_COUNT;c++)
        if(floatabs(x-CampPos[c][0])<CampHalfSize[c][0] && floatabs(y-CampPos[c][1])<CampHalfSize[c][1]) return c;
    return -1;
}
stock Float:CampWallGround(c,Float:x,Float:y) {
    new Float:ground;
    if(!TerrainHeight(x,y,ground) || ground<0.4 || floatabs(ground-(CampPos[c][2]-0.9))>16.0) ground=CampPos[c][2]-0.9;
    return ground;
}
stock CampWall(c,Float:x,Float:y,Float:angle) {
    new Float:z=CampWallGround(c,x,y);
    return CreateObject(19450,x,y,z+1.15,0.0,0.0,angle,240.0);
}
stock LoadCampGates() {
    for(new c;c<CAMP_COUNT;c++) {
        new Float:x=CampPos[c][0],Float:y=CampPos[c][1];
        new Float:hx=CampHalfSize[c][0],Float:hy=CampHalfSize[c][1];
        CampGateX[c]=x;
        CampGateY[c]=y-hy;
        new Float:base=CampPos[c][2]-0.9,Float:best=1000.0;
        for(new step=-5;step<=5;step++) {
            new Float:sx=x+float(step)*5.0,Float:ground;
            if(!TerrainWalkable(sx,CampGateY[c],ground)) continue;
            new Float:grade=floatabs(ground-base)*2.0+floatabs(float(step))*0.4;
            if(grade<best) {best=grade;CampGateX[c]=sx;}
        }
        CampGateZ[c]=CampWallGround(c,CampGateX[c],CampGateY[c]);
        for(new Float:offset=-hy+5.0;offset<hy+0.1;offset+=10.0) {
            CampWall(c,x-hx,y+offset,0.0);
            CampWall(c,x+hx,y+offset,0.0);
        }
        for(new Float:left=x-hx;left<x-5.5;left+=10.0) {
            new Float:center=left+5.0<x-10.8?left+5.0:x-10.8;
            CampWall(c,center,y+hy,90.0);
        }
        for(new Float:left=x+5.5;left<x+hx;left+=10.0) {
            new Float:center=left+5.0<x+hx-5.0?left+5.0:x+hx-5.0;
            CampWall(c,center,y+hy,90.0);
        }
        CampExitZ[c]=CampWallGround(c,x,y+hy);
        CampExitObject[c]=CreateObject(980,x,y+hy,CampExitZ[c]+2.8,0.0,0.0,0.0,185.0);
        RussianLabel("Аварийный выход · только из лагеря",0xF1C77CFF,x,y+hy,CampExitZ[c]+3.0,38.0,0);
        for(new Float:left=x-hx;left<CampGateX[c]-5.5;left+=10.0) {
            new Float:center=left+5.0<CampGateX[c]-10.8 ? left+5.0:CampGateX[c]-10.8;
            CampWall(c,center,y-hy,90.0);
        }
        for(new Float:left=CampGateX[c]+5.5;left<x+hx;left+=10.0) {
            new Float:center=left+5.0<x+hx-5.0 ? left+5.0:x+hx-5.0;
            CampWall(c,center,y-hy,90.0);
        }
        CampGateObject[c]=CreateObject(980,CampGateX[c],CampGateY[c],CampGateZ[c]+2.8,0.0,0.0,0.0,250.0);
        new label[176];
        format(label,sizeof label,"%s\nШлюз лагеря · Alt у ворот",CampNames[c]);
        RussianLabel(label,0xF1C77CFF,CampGateX[c],CampGateY[c],CampGateZ[c]+3.0,55.0,0);
        for(new side=-1;side<=1;side+=2) {
            new Float:gx=CampGateX[c]+float(side)*8.0,Float:gy=CampGateY[c]+6.0,Float:gz=CampWallGround(c,gx,gy);
            CreateObject(3279,gx,gy,gz,0.0,0.0,0.0,220.0);
            CreateObject(1459,gx,CampGateY[c]-8.0,CampWallGround(c,gx,CampGateY[c]-8.0)+0.6,0.0,0.0,20.0,180.0);
        }
    }
    return 1;
}
stock CampGateNear(p,Float:range=9.5) {
    if(GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0) return -1;
    for(new c;c<CAMP_COUNT;c++) if(IsPlayerInRangeOfPoint(p,range,CampGateX[c],CampGateY[c],CampGateZ[c]+0.9)) return c;
    for(new c;c<CAMP_COUNT;c++) if(IsPlayerInRangeOfPoint(p,range,CampPos[c][0],CampPos[c][1]+CampHalfSize[c][1],CampExitZ[c]+0.9)) return c+CAMP_COUNT;
    return -1;
}
stock MarkCampEntrance(p,c) {
    if(c<0 || c>=CAMP_COUNT || GetPlayerVirtualWorld(p)!=0) return 0;
    new Float:x=CampGateX[c],Float:y=CampGateY[c]-5.0,Float:z=CampWallGround(c,x,y);
    FieldWaypoint(p,x,y,z+0.9,5.0,CampNames[c]);
    HudNotice(p,"Лагерь отмечен на радаре");
    return 1;
}
stock bool:CampGatePassage(c,Float:x,Float:y,Float:z) {
    return c>=0 && CampIntegrity[c]>0 && CampGateUntil[c]>gettime() && floatabs(x-CampGateX[c])<5.6 &&
        floatabs(y-CampGateY[c])<7.0 && floatabs(z-CampGateZ[c])<4.0;
}
stock bool:CampGateCrossingAllowed(before,after,Float:x,Float:y,Float:z) {
    if(before==after) return true;
    new c=after>=0?after:before;
    if(CampGatePassage(c,x,y,z)) return true;
    return before==c && after<0 && CampExitUntil[c]>gettime() &&
        floatabs(x-CampPos[c][0])<5.6 && floatabs(y-CampPos[c][1]-CampHalfSize[c][1])<7.0 && floatabs(z-CampExitZ[c])<4.0;
}
stock bool:CampBlocksCrossing(Float:x,Float:y,Float:tx,Float:ty,Float:z) {
    return !CampGateCrossingAllowed(CampBoundaryXY(x,y),CampBoundaryXY(tx,ty),tx,ty,z);
}
stock CampGateRequest(p,gate) {
    if(gate<0 || gate>=2*CAMP_COUNT || DownUntil[p] || CampGateNear(p)!=gate) return 0;
    new c=gate%CAMP_COUNT;
    if(gate>=CAMP_COUNT) {
        if(PlayerCamp(p)!=c) {HudNotice(p,"Этот выход открывается только из лагеря.");return 0;}
        if(CampIntegrity[c]>0 && LWHordeState[c]!=2) {HudNotice(p,"В обычное время используй южные ворота.");return 0;}
        if(!IsValidObject(CampExitObject[c])) return 0;
        CampExitUntil[c]=gettime()+16;
        MoveObject(CampExitObject[c],CampPos[c][0],CampPos[c][1]+CampHalfSize[c][1],CampExitZ[c]+10.0,5.0);
        HudNotice(p,"Аварийные ворота открываются. Проход только наружу.");
        return 1;
    }
    if(!CampIntegrity[c]) {HudNotice(p,"Ворота заклинило. Из лагеря можно выйти через северный аварийный выход.");return 0;}
    if(CampGateUntil[c]>gettime()) {
        HudNotice(p,"Ворота открыты. Проходи.");
        return 1;
    }
    if(GateRequest[p]==c+1) {
        new message[110];format(message,sizeof message,"Проверка идёт. Осталось %d сек.",GateReady[p]>gettime()?GateReady[p]-gettime():0);
        HudNotice(p,message);
        return 1;
    }
    new Float:x,Float:y,Float:z;
    GetPlayerPos(p,x,y,z);
    new wait=CampBoundaryXY(x,y)==c ? 2:6;
    if(BasePowered[c] && !BlackoutCircuit(c,1)) wait+=4;
    GateRequest[p]=c+1;
    GateReady[p]=gettime()+wait;
    if(wait>6) HudNotice(p,"Шлюз обесточен. Охрана готовит ручное открытие.");
    else HudNotice(p,wait==2 ? "Охрана готовит выход. Оставайся у ворот.":"Карантинная проверка: 6 секунд. Оставайся у ворот.");
    return 1;
}
stock TickCampGates() {
    new now=gettime();
    for(new p;p<MAX_PLAYERS;p++) if(GateRequest[p]) {
        new c=GateRequest[p]-1;
        if(!Auth[p] || !Spawned[p] || DownUntil[p] || CampGateNear(p)!=c) {GateRequest[p]=0;continue;}
        if(GateReady[p]>now) continue;
        GateRequest[p]=0;
        new Float:x,Float:y,Float:z;GetPlayerPos(p,x,y,z);
        if(CampBoundaryXY(x,y)!=c && InfectedNear(CampGateX[c],CampGateY[c]-3.0,CampGateZ[c]+0.9,16.0)>0) {
            HudNotice(p,"Вход закрыт: у ворот заражённые. Уведи их или зачисти проход.");
            continue;
        }
        if(!CampIntegrity[c] || !IsValidObject(CampGateObject[c])) {HudNotice(p,"Ворота повреждены.");continue;}
        CampGateUntil[c]=now+15;
        MoveObject(CampGateObject[c],CampGateX[c],CampGateY[c],CampGateZ[c]+10.0,5.0);
        HudNotice(p,"Ворота открываются на 15 секунд.");
    }
    for(new c;c<CAMP_COUNT;c++) if(CampGateUntil[c] && (CampGateUntil[c]<=now || !CampIntegrity[c])) {
        new bool:obstructed;
        for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && GetPlayerVirtualWorld(p)==0 &&
            IsPlayerInRangeOfPoint(p,4.5,CampGateX[c],CampGateY[c],CampGateZ[c]+0.9)) {obstructed=true;break;}
        if(obstructed) {CampGateUntil[c]=now+1;continue;}
        CampGateUntil[c]=0;
        MoveObject(CampGateObject[c],CampGateX[c],CampGateY[c],CampGateZ[c]+2.8,5.0);
    }
    for(new c;c<CAMP_COUNT;c++) if(CampExitUntil[c] && CampExitUntil[c]<=now) {
        new bool:obstructed;
        for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && GetPlayerVirtualWorld(p)==0 &&
            IsPlayerInRangeOfPoint(p,5.5,CampPos[c][0],CampPos[c][1]+CampHalfSize[c][1],CampExitZ[c]+0.9)) {obstructed=true;break;}
        if(obstructed) {CampExitUntil[c]=now+1;continue;}
        CampExitUntil[c]=0;
        MoveObject(CampExitObject[c],CampPos[c][0],CampPos[c][1]+CampHalfSize[c][1],CampExitZ[c]+2.8,5.0);
    }
}
stock CheckCampCrossing(p) {
    if(!Auth[p] || !Spawned[p] || GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0 || GetPlayerState(p)==PLAYER_STATE_PASSENGER) {
        GateTracked[p]=false;
        return 1;
    }
    new Float:x,Float:y,Float:z;
    if(!GetPlayerPos(p,x,y,z)) return 1;
    new current=CampBoundaryXY(x,y);
    if(GateTracked[p] && current!=GatePrevious[p]) {
        if(!CampGateCrossingAllowed(GatePrevious[p],current,x,y,z)) {
            new v=GetPlayerVehicleID(p);
            if(GetPlayerState(p)==PLAYER_STATE_DRIVER && v) {
                SetVehicleVelocity(v,0.0,0.0,0.0);
                SetVehiclePos(v,GatePreviousPos[p][0],GatePreviousPos[p][1],GatePreviousPos[p][2]);
            }
            else SetPlayerPos(p,GatePreviousPos[p][0],GatePreviousPos[p][1],GatePreviousPos[p][2]);
            if(GateHintAfter[p]<=gettime()) {
                GateHintAfter[p]=gettime()+8;
                HudNotice(p,"Периметр закрыт. Используй Alt у ворот.");
            }
            return 0;
        }
    }
    GateTracked[p]=true;GatePrevious[p]=current;
    GatePreviousPos[p][0]=x;GatePreviousPos[p][1]=y;GatePreviousPos[p][2]=z;
    return 1;
}
