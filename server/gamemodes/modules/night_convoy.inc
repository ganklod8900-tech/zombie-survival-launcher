// One shared physical crate. The row is authoritative across reconnects and restarts.
#define NIGHT_DOCK 2
#define NIGHT_CAMP 1
#define NIGHT_PAGE 47
#define NIGHT_SPACE 8
enum { NIGHT_IDLE, NIGHT_DOCKED, NIGHT_HAND, NIGHT_TRUNK, NIGHT_GROUND, NIGHT_DONE };
enum { NIGHT_FRONT, NIGHT_SIDE, NIGHT_PICKUP, NIGHT_DROP, NIGHT_DELIVER };

new NightPhase,NightSerial,NightCarrier,NightVehicle,NightUntil;
new NightObject=INVALID_OBJECT_ID,Text3D:NightLabel=Text3D:INVALID_3DTEXT_ID;
new Float:NightPosition[3];
new bool:NightLighting[MAX_PLAYERS];

stock bool:NightActive() {return NightPhase>=NIGHT_DOCKED && NightPhase<=NIGHT_GROUND;}
stock bool:NightDockGuards(site) {return site==NIGHT_DOCK && NightActive();}
stock bool:NightDockArea(Float:x,Float:y) {
    new Float:dx=x-LWRaidEntry[NIGHT_DOCK][0],Float:dy=y-LWRaidEntry[NIGHT_DOCK][1];
    return NightActive() && dx*dx+dy*dy<60000.0;
}
stock bool:NightRead() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT serial,phase,carrier,vehicle,x,y,z,until_at FROM night_convoy WHERE id=1;");
    if(!r || DB_GetRowCount(r)!=1) {if(r) DB_FreeResultSet(r);return false;}
    new serial=DB_GetFieldInt(r,0),phase=DB_GetFieldInt(r,1);
    NightCarrier=DB_GetFieldInt(r,2);NightVehicle=DB_GetFieldInt(r,3);
    NightPosition[0]=DB_GetFieldFloat(r,4);NightPosition[1]=DB_GetFieldFloat(r,5);NightPosition[2]=DB_GetFieldFloat(r,6);
    NightUntil=DB_GetFieldInt(r,7);
    DB_FreeResultSet(r);
    new bool:refresh=serial!=NightSerial || phase!=NightPhase;
    NightSerial=serial;NightPhase=phase;
    if(refresh) {
        if(IsValidObject(NightObject)) DestroyObject(NightObject);
        if(IsValid3DTextLabel(NightLabel)) Delete3DTextLabel(NightLabel);
        NightObject=INVALID_OBJECT_ID;NightLabel=Text3D:INVALID_3DTEXT_ID;
        if(phase==NIGHT_GROUND) {
            NightObject=CreateObject(964,NightPosition[0],NightPosition[1],NightPosition[2]-0.75,0.0,0.0,0.0,160.0);
            NightLabel=RussianLabel("Груз конвоя · Alt",0xFFD28AFF,NightPosition[0],NightPosition[1],NightPosition[2]+0.3,24.0,0);
        }
        for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && RaidCurrent(p)==NIGHT_DOCK) NightShowRoom(p);
    }
    return true;
}
stock NightExterior(Float:fromX,Float:fromY,Float:fromZ,&Float:x,&Float:y,&Float:z) {
    if(floatabs(fromX)<2995.0 && floatabs(fromY)<2995.0 && TerrainWalkable(fromX,fromY,z) && floatabs(z+0.9-fromZ)<6.0) {
        x=fromX;y=fromY;z+=0.9;return 1;
    }
    if(RaidServiceLanding(NIGHT_DOCK,x,y,z)) return 1;
    x=LWRaidEntry[NIGHT_DOCK][0];y=LWRaidEntry[NIGHT_DOCK][1];z=LWRaidEntry[NIGHT_DOCK][2];
    return 1;
}
stock bool:NightStage(phase,carrier,vehicle,Float:x,Float:y,Float:z,untilAt=0) {
    new q[410],c[18]="NULL",v[18]="NULL";
    if(carrier) format(c,sizeof c,"%d",carrier);
    if(vehicle) format(v,sizeof v,"%d",vehicle);
    format(q,sizeof q,"UPDATE night_convoy SET serial=serial+1,phase=%d,carrier=%s,vehicle=%s,x=%.5f,y=%.5f,z=%.5f,until_at=%d WHERE id=1 AND serial=%d;",phase,c,v,x,y,z,untilAt,NightSerial);
    return SQL(q) && Scalar("SELECT changes();")==1;
}
stock bool:NightPoint(id,&Float:x,&Float:y,&Float:z) {
    switch(id) {
        case NIGHT_FRONT: {x=LWRaidEntry[NIGHT_DOCK][0];y=LWRaidEntry[NIGHT_DOCK][1];z=LWRaidEntry[NIGHT_DOCK][2];}
        case NIGHT_SIDE: return RaidServiceLanding(NIGHT_DOCK,x,y,z);
        case NIGHT_PICKUP: {
            if(NightPhase==NIGHT_DOCKED) {x=1000.0;y=1012.0;z=300.9;}
            else {x=NightPosition[0];y=NightPosition[1];z=NightPosition[2];}
        }
        case NIGHT_DELIVER: {x=CampPos[NIGHT_CAMP][0]+10.0;y=CampPos[NIGHT_CAMP][1]+5.0;z=CampPos[NIGHT_CAMP][2];}
        default:return false;
    }
    return true;
}
stock bool:NightLoad() {
    if(!NightRead()) return false;
    new Float:labelX,Float:labelY,Float:labelZ;
    if(NightPoint(NIGHT_SIDE,labelX,labelY,labelZ))
        RussianLabel("Служебный вход склада · Ночной конвой",0xFFD28AFF,labelX,labelY,labelZ+1.0,22.0,0);
    NightPoint(NIGHT_DELIVER,labelX,labelY,labelZ);
    RussianLabel("Приём груза · Ночной конвой",0xFFD28AFF,labelX,labelY,labelZ+1.0,20.0,0);
    if(NightPhase==NIGHT_HAND || (NightPhase==NIGHT_TRUNK && CarByID(NightVehicle)==INVALID_VEHICLE_ID)) {
        if(!SQL("BEGIN IMMEDIATE;")) return false;
        new Float:x,Float:y,Float:z;
        NightExterior(NightPosition[0],NightPosition[1],NightPosition[2],x,y,z);
        if(!NightStage(NIGHT_GROUND,0,0,x,y,z) || !SQL("COMMIT;")) return Rollback();
        return NightRead();
    }
    return true;
}
stock NightTrunkSpace(v) {
    return NightPhase==NIGHT_TRUNK && NightVehicle==VehicleID[v] ? NIGHT_SPACE:0;
}
stock bool:NightCheckpoint(p) {
    if(NightPhase!=NIGHT_HAND || Account[p]!=NightCarrier || World[p]!=0 || Inside[p]!=0) return true;
    new q[240],Float:x,Float:y,Float:z;
    NightExterior(PX[p],PY[p],PZ[p],x,y,z);
    format(q,sizeof q,"UPDATE night_convoy SET x=%.5f,y=%.5f,z=%.5f WHERE id=1 AND serial=%d;",x,y,z,NightSerial);
    return SQL(q);
}
stock bool:NightVehicleCheckpoint(v) {
    if(!NightTrunkSpace(v)) return true;
    new Float:x,Float:y,Float:z,Float:sx,Float:sy,Float:sz;
    GetVehiclePos(v,x,y,z);NightExterior(x,y,z,sx,sy,sz);
    if(VDead[v]) return NightStage(NIGHT_GROUND,0,0,sx,sy,sz);
    new q[230];format(q,sizeof q,"UPDATE night_convoy SET x=%.5f,y=%.5f,z=%.5f WHERE id=1 AND serial=%d;",sx,sy,sz,NightSerial);
    return SQL(q);
}
stock bool:NightGroundFromPlayer(p,bool:sample) {
    if(NightPhase!=NIGHT_HAND || Account[p]!=NightCarrier) return false;
    new Float:x=NightPosition[0],Float:y=NightPosition[1],Float:z=NightPosition[2];
    if(sample && World[p]==0 && Inside[p]==0 && Spawned[p] && IsPlayerConnected(p)) GetPlayerPos(p,x,y,z);
    new Float:sx,Float:sy,Float:sz;
    NightExterior(x,y,z,sx,sy,sz);
    if(!SQL("BEGIN IMMEDIATE;")) return false;
    if(!NightStage(NIGHT_GROUND,0,0,sx,sy,sz) || !SQL("COMMIT;")) return Rollback();
    return NightRead();
}
stock NightLeave(p,bool:sample) {
    if(Healthy && Auth[p] && NightPhase==NIGHT_HAND && Account[p]==NightCarrier) {
        if(!sample && !NightRead()) return 0;
        NightGroundFromPlayer(p,sample);
    }
    NightLighting[p]=false;
    return 1;
}
stock bool:NightNear(p,id,Float:range=4.0) {
    new Float:x,Float:y,Float:z;
    return NightPoint(id,x,y,z) && IsPlayerInRangeOfPoint(p,range,x,y,z);
}
stock bool:NightStart(p,bool:place=true) {
    if((NightPhase!=NIGHT_IDLE && (NightPhase!=NIGHT_DONE || NightUntil>gettime())) ||
       (place && PlayerCamp(p)<0) || !BeginPlayer(p)) return false;
    if(!NightStage(NIGHT_DOCKED,0,0,0.0,0.0,0.0) || !CommitPlayer(p,"night_convoy_start")) return Rollback();
    return NightRead();
}
stock bool:NightTake(p,bool:place=true) {
    if(NightPhase!=NIGHT_DOCKED && NightPhase!=NIGHT_GROUND) return false;
    if(place && (!NightNear(p,NIGHT_PICKUP) || DownUntil[p] || GetPlayerState(p)!=PLAYER_STATE_ONFOOT ||
       (NightPhase==NIGHT_DOCKED ? RaidCurrent(p)!=NIGHT_DOCK : World[p]!=0 || Inside[p]!=0))) return false;
    if(!BeginPlayer(p)) return false;
    new Float:x=NightPosition[0],Float:y=NightPosition[1],Float:z=NightPosition[2];
    if(NightPhase==NIGHT_DOCKED) {
        if(!NightPoint(NIGHT_SIDE,x,y,z)) NightPoint(NIGHT_FRONT,x,y,z);
    }
    if(!NightStage(NIGHT_HAND,Account[p],0,x,y,z) || !CommitPlayer(p,"night_convoy_take")) return Rollback();
    return NightRead();
}
stock bool:NightMoveTrunk(p,v,bool:load,bool:place=true) {
    if(!CarStopped(v) || GetVehicleVirtualWorld(v)!=0 || VehicleInWorkshop(v) || !CanUseCarTrunk(p,v) || DownUntil[p] ||
       (place && (!CarJobNear(p,v) || World[p]!=0 || Inside[p]!=0))) return false;
    if(load ? (NightPhase!=NIGHT_HAND || Account[p]!=NightCarrier) : !NightTrunkSpace(v)) return false;
    if(!BeginPlayer(p)) return false;
    new q[180],Float:x,Float:y,Float:z;
    if(load) {
        format(q,sizeof q,"SELECT COALESCE(sum(qty),0) FROM vehicle_cargo WHERE vehicle_id=%d;",VehicleID[v]);
        if(Scalar(q)+NIGHT_SPACE+BlackoutCargoSpace(v)>VehicleCapacity(v)) return Rollback();
    }
    GetVehiclePos(v,x,y,z);
    if(!SnapshotVehicle(v) || !NightStage(load?NIGHT_TRUNK:NIGHT_HAND,load?0:Account[p],load?VehicleID[v]:0,x,y,z) ||
       !CommitPlayer(p,load?"night_convoy_load":"night_convoy_unload")) return Rollback();
    VRevision[v]++;
    return NightRead();
}
stock bool:NightDeliver(p,bool:place=true) {
    if(NightPhase!=NIGHT_HAND || NightCarrier!=Account[p] || DownUntil[p] ||
       (place && (GetPlayerState(p)!=PLAYER_STATE_ONFOOT ||
        ((PlayerCamp(p)!=NIGHT_CAMP || !NightNear(p,NIGHT_DELIVER,7.0)) &&
         (CampIntegrity[NIGHT_CAMP]!=0 || CampGateNear(p)!=NIGHT_CAMP)))) || !BeginPlayer(p)) return false;
    if(!NightStage(NIGHT_DONE,0,0,0.0,0.0,0.0,gettime()+600) ||
       !CampRepairStage(NIGHT_CAMP) || !LivingAddStock(NIGHT_CAMP,7,8) ||
       !LivingAddStock(NIGHT_CAMP,4,4) || !StageXP(p,0,30) ||
       !CommitPlayer(p,"night_convoy_delivery")) return Rollback();
    AcceptXP(p,0,30);
    return NightRead() && LoadCampSecurity();
}
stock NightTickPlayer(p) {
    new bool:night=(World[p]==0 && Inside[p]==0 && NightDockArea(PX[p],PY[p])) ||
        (RaidCurrent(p)==NIGHT_DOCK && NightActive());
    new hour=night ? 23:GetWorldTime(),current,minute;
    GetPlayerTime(p,current,minute);
    if(night!=NightLighting[p] || current!=hour) {
        NightLighting[p]=night;
        SetPlayerTime(p,hour,0);
    }
}

new NightRoomBox[MAX_PLAYERS],bool:NightRoomShown[MAX_PLAYERS];
stock NightHideRoom(p) {
    if(NightRoomShown[p] && IsValidPlayerObject(p,NightRoomBox[p])) DestroyPlayerObject(p,NightRoomBox[p]);
    NightRoomShown[p]=false;
}
stock NightShowRoom(p) {
    NightHideRoom(p);
    if(NightPhase==NIGHT_DOCKED && RaidCurrent(p)==NIGHT_DOCK) {
        NightRoomBox[p]=CreatePlayerObject(p,964,1000.0,1012.0,300.15,0.0,0.0,0.0,100.0);
        NightRoomShown[p]=IsValidPlayerObject(p,NightRoomBox[p]);
    }
}
stock NightAlt(p,&target) {
    if(!NightActive()) return 0;
    if(RaidCurrent(p)>=0) {
        if(RaidCurrent(p)==NIGHT_DOCK && NightPhase==NIGHT_DOCKED && NightNear(p,NIGHT_PICKUP)) {target=NIGHT_PICKUP;return 1;}
        return 0;
    }
    if(World[p]!=0 || Inside[p]!=0 || (GetPlayerState(p)!=PLAYER_STATE_ONFOOT && !IsPlayerNPC(p))) return 0;
    if(NightPhase==NIGHT_DOCKED) {
        if(NightNear(p,NIGHT_FRONT)) {target=NIGHT_FRONT;return 1;}
        if(NightNear(p,NIGHT_SIDE)) {target=NIGHT_SIDE;return 1;}
    }
    if(NightPhase==NIGHT_GROUND && NightNear(p,NIGHT_PICKUP)) {target=NIGHT_PICKUP;return 1;}
    if(NightPhase==NIGHT_HAND && NightCarrier==Account[p] && NightNear(p,NIGHT_DELIVER,7.0)) {target=NIGHT_DELIVER;return 1;}
    return 0;
}
stock bool:NightEnter(p,bool:side) {
    if(NightPhase!=NIGHT_DOCKED) return false;
    if(!RaidEnter(p,NIGHT_DOCK,true,side)) return false;
    if(!side) EmitNoise(16000,LWRaidEntry[NIGHT_DOCK][0],LWRaidEntry[NIGHT_DOCK][1],LWRaidEntry[NIGHT_DOCK][2],110.0,22);
    return true;
}
