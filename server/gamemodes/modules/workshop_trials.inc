#define MOD_TRACK_STAGES 4
new const Float:ModTrackXY[][2]={{-2201.0,-2350.0},{-2180.0,-2288.0},{-2250.0,-2255.0},{-2220.0,-2200.0}};
new const ModTrackNames[][]={"Старт у Энджел-Пайн","Прямой участок","Лесной объезд","Финиш на подъёме"};
new const ModCourseNames[][]={"Ходовое испытание","Испытание на буксире"};
new Float:ModTrackZ[MOD_TRACK_STAGES],bool:ModTrackReady;
new TrialCourse[MAX_PLAYERS],TrialStage[MAX_PLAYERS],TrialStart[MAX_PLAYERS],TrialStable[MAX_PLAYERS],TrialTow[MAX_PLAYERS],TrialLoad[MAX_PLAYERS],TrialPull[MAX_PLAYERS];
new Float:TrialFuel[MAX_PLAYERS],Float:TrialLastFuel[MAX_PLAYERS],Float:TrialFill[MAX_PLAYERS];

stock bool:ModTrackLoad() {
    for(new i;i<MOD_TRACK_STAGES;i++) {
        if(!TerrainWalkable(ModTrackXY[i][0],ModTrackXY[i][1],ModTrackZ[i])) return false;
        ModTrackZ[i]+=0.9;
    }
    ModTrackReady=true;
    for(new i;i<MOD_TRACK_STAGES;i++) {
        new Float:x=ModTrackXY[i][0],Float:y=ModTrackXY[i][1],Float:z;
        RussianLabel(ModTrackNames[i],0xBDD8F2FF,x,y,ModTrackZ[i]+0.7,25.0,0);
        if(TerrainWalkable(x+7.0,y,z)) CreateObject(1238,x+7.0,y,z+0.4,0.0,0.0,0.0,100.0);
    }
    return true;
}
stock bool:ModTrialPoint(p,stage) {
    if(stage<0 || stage>=MOD_TRACK_STAGES) return false;
    TrialStage[p]=stage;
    return FieldWaypoint(p,ModTrackXY[stage][0],ModTrackXY[stage][1],ModTrackZ[stage],11.0,ModTrackNames[stage]);
}
stock ModTrialReset(p) {
    TrialCourse[p]=0;TrialStage[p]=0;TrialStart[p]=0;TrialStable[p]=0;TrialTow[p]=0;
}
stock bool:ModTrialOwnedMark(p) {
    new step=TrialStage[p];
    return FieldWaypointActive[p] && FieldWaypointPos[p][0]==ModTrackXY[step][0] &&
        FieldWaypointPos[p][1]==ModTrackXY[step][1] && FieldWaypointPos[p][2]==ModTrackZ[step];
}
stock bool:ModTrialSelect(p,course) {
    if(!ModTrackReady || course<0 || course>1 || World[p]!=0 || Inside[p]!=0 || DownUntil[p]) return false;
    ModTrialReset(p);TrialCourse[p]=course+1;
    if(!ModTrialPoint(p,0)) {ModTrialReset(p);return false;}
    HudNotice(p,course?"Подведи к старту машину с рабочей сцепкой.":"Подведи свою машину к старту испытаний.");
    return true;
}
stock bool:ModTrialRecord(p,v,course,seconds,Float:used,load,pull) {
    if(!BeginPlayer(p)) return false;
    new q[455];
    format(q,sizeof q,"DELETE FROM workshop_trials WHERE vehicle=%d AND course=%d AND entry=1;",VehicleID[v],course);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE workshop_trials SET entry=1 WHERE vehicle=%d AND course=%d AND entry=0;",VehicleID[v],course);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"INSERT INTO workshop_trials VALUES(%d,%d,0,%d,%.4f,%d,%d,%d);",VehicleID[v],course,seconds,used,load,gettime(),pull);
    if(!SQL(q) || !SnapshotVehicle(v) || !CommitPlayer(p,"workshop_trial")) return Rollback();
    VRevision[v]++;ModMarkSaved(v);
    return true;
}
stock bool:ModTrialEnter(p) {
    if(!TrialCourse[p] || !ModTrialOwnedMark(p)) return false;
    new step=TrialStage[p],course=TrialCourse[p]-1;
    new v=GetPlayerVehicleID(p);
    if(v<=0 || v>=MAX_VEHICLES || !VehicleID[v] || VDead[v] || DownUntil[p] ||
        GetPlayerVehicleSeat(p)!=0 || !FieldCanManage(p,v) || !CanDriveCar(p,v) ||
        GetVehicleVirtualWorld(v)!=0) {
        HudNotice(p,"Испытание засчитывается водителю своей машины.");
        return true;
    }
    new Float:x,Float:y,Float:z;
    if(!GetVehiclePos(v,x,y,z)) return true;
    x-=ModTrackXY[step][0];y-=ModTrackXY[step][1];z-=ModTrackZ[step];
    if(x*x+y*y+z*z>144.0) return true;
    new target=VTowTarget[v],tow=target ? VehicleID[target]:0,
        load=VPayloadWeight[v]+WorldCargoSpace(v)+(target?VPayloadWeight[target]+WorldCargoSpace(target):0);
    if(step==0) {
        if((course==1 && !tow) || (!course && tow)) {
            HudNotice(p,course?"Сначала зацепи вторую машину.":"Для ходового испытания отцепи вторую машину.");
            return true;
        }
        TrialStart[p]=gettime();TrialStable[p]=VehicleID[v];TrialLoad[p]=load;TrialTow[p]=tow;TrialFuel[p]=VFuel[v];TrialLastFuel[p]=VFuel[v];TrialFill[p]=RefuelAmount(v);
        TrialPull[p]=floatround(ModPull(v)*100.0);
        ModTrialPoint(p,1);
        HudNotice(p,"Заезд начался. Следуй по меткам.");
        return true;
    }
    if(TrialStable[p]!=VehicleID[v] || TrialLoad[p]!=load || TrialTow[p]!=tow ||
        VFuel[v]>TrialLastFuel[p]+0.1 || gettime()-TrialStart[p]>1200) {
        ModTrialReset(p);FieldWaypointClear(p);
        HudNotice(p,"Заезд прерван. Машина, груз и сцепка должны остаться прежними.");
        return true;
    }
    if(step+1<MOD_TRACK_STAGES) {ModTrialPoint(p,step+1);return true;}
    new elapsed=gettime()-TrialStart[p];
    new Float:used=(TrialFuel[p]-VFuel[v])/TrialFill[p];if(used<0.0) used=0.0;
    new bool:ok=ModTrialRecord(p,v,course,elapsed>0?elapsed:1,used,load,TrialPull[p]);
    ModTrialReset(p);FieldWaypointClear(p);
    if(ok) {
        new text[200];format(text,sizeof text,"Заезд сохранён · %d сек · топлива %.2f кан. · груз %d.",elapsed>0?elapsed:1,used,load);
        HudNotice(p,text);
    }
    return true;
}
stock ModTrialTick(p) {
    if(!TrialCourse[p]) return 0;
    if(!ModTrialOwnedMark(p) || World[p]!=0 || Inside[p]!=0) {ModTrialReset(p);return 0;}
    new step=TrialStage[p];
    if(step>0) {
        new v=GetPlayerVehicleID(p);
        if(v<=0 || v>=MAX_VEHICLES || VehicleID[v]!=TrialStable[p] || GetPlayerVehicleSeat(p)!=0 ||
            VFuel[v]>TrialLastFuel[p]+0.1 || gettime()-TrialStart[p]>1200) {
            ModTrialReset(p);FieldWaypointClear(p);
            HudNotice(p,"Заезд прерван. Сохраняй машину, топливо и место водителя.");
            return 0;
        }
        TrialLastFuel[p]=VFuel[v];
    }
    if(IsPlayerInRangeOfPoint(p,11.0,ModTrackXY[step][0],ModTrackXY[step][1],ModTrackZ[step])) ModTrialEnter(p);
    return 1;
}
