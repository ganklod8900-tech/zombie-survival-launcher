#define NOISE_SLOTS 32
new NoiseUntil[NOISE_SLOTS],NoiseSource[NOISE_SLOTS],Float:NoisePos[NOISE_SLOTS][3],Float:NoiseRadius[NOISE_SLOTS];
new LureObject[MAX_PLAYERS],LureUntil[MAX_PLAYERS],LureAfter[MAX_PLAYERS];
stock EmitNoise(source,Float:x,Float:y,Float:z,Float:radius,seconds) {
    DistrictNoise(x,y,z,radius);LivingNoise(x,y,z,radius);
    new slot=-1,oldest=0;
    for(new i;i<NOISE_SLOTS;i++) {
        if(NoiseSource[i]==source && NoiseUntil[i]>gettime()) {slot=i;break;}
        if(NoiseUntil[i]<NoiseUntil[oldest]) oldest=i;
    }
    if(slot<0) {slot=oldest;}
    NoiseSource[slot]=source;NoiseUntil[slot]=gettime()+seconds;NoiseRadius[slot]=radius;NoisePos[slot][0]=x;NoisePos[slot][1]=y;NoisePos[slot][2]=z;
}
stock HeardNoise(Float:x,Float:y,Float:z) {
    new best=-1;new Float:score=0.0;
    for(new i;i<NOISE_SLOTS;i++) if(NoiseUntil[i]>gettime()) {
        new Float:dx=x-NoisePos[i][0],Float:dy=y-NoisePos[i][1],Float:dz=z-NoisePos[i][2];new Float:d=floatsqroot(dx*dx+dy*dy+dz*dz);
        if(d<NoiseRadius[i] && NoiseRadius[i]-d>score) {score=NoiseRadius[i]-d;best=i;}
    }
    return best;
}
stock bool:PlaceLure(playerid) {
    if(DownUntil[playerid] || LureAfter[playerid]>gettime() || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0 || !BeginPlayer(playerid)) return false;
    if(!Spend(playerid,9,1) || !Spend(playerid,6,1) || !CommitPlayer(playerid,"noise_lure")) return Rollback();
    if(LureUntil[playerid]>0) DestroyObject(LureObject[playerid]);
    LureObject[playerid]=CreateObject(1271,PX[playerid],PY[playerid],PZ[playerid]-0.6,0,0,0);LureUntil[playerid]=gettime()+45;LureAfter[playerid]=gettime()+60;
    EmitNoise(5000+playerid,PX[playerid],PY[playerid],PZ[playerid],180.0,45);return true;
}
stock TickNoise() {
    for(new p;p<MAX_PLAYERS;p++) {
        if(LureUntil[p]>0 && LureUntil[p]<=gettime()) {DestroyObject(LureObject[p]);LureUntil[p]=0;}
    }
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && !VDead[v]) {
        new engine,lights,alarm,doors,bonnet,boot,objective;GetVehicleParamsEx(v,engine,lights,alarm,doors,bonnet,boot,objective);
        if(AlarmUntil[v]>0 && AlarmUntil[v]<=gettime()) {SetVehicleParamsEx(v,engine,lights,0,doors,bonnet,boot,objective);AlarmUntil[v]=0;alarm=0;}
        if(engine==1 || alarm==1) {new Float:x,Float:y,Float:z;GetVehiclePos(v,x,y,z);EmitNoise(1000+v,x,y,z,alarm==1 ? 132.0:float(FieldNoiseRadius(v)),3);}
    }

}

stock bool:SpendFirearmRound(playerid,WEAPON:weaponid) {
    if(!Healthy || !Auth[playerid] || weaponid<WEAPON_COLT45 || weaponid>WEAPON_SNIPER) return false;
    new q[256];format(q,sizeof q,"UPDATE weapons SET ammo=ammo-1 WHERE account_id=%d AND weapon=%d AND ammo>0;",Account[playerid],_:weaponid);
    return SQL(q) && Scalar("SELECT changes();")==1;
}

public OnPlayerWeaponShot(playerid,WEAPON:weaponid,BULLET_HIT_TYPE:hittype,hitid,Float:fX,Float:fY,Float:fZ) {
    #pragma unused fX,fY,fZ
    if(!Healthy || !Auth[playerid] || !Spawned[playerid] || DownUntil[playerid] || weaponid<WEAPON_COLT45 || weaponid>WEAPON_SNIPER || GetPlayerWeapon(playerid)!=weaponid) return 0;
    if(!SpendFirearmRound(playerid,weaponid)) return 0;
    if(GetPlayerInterior(playerid)==0 && GetPlayerVirtualWorld(playerid)==0) {Capture(playerid);EmitNoise(100+playerid,PX[playerid],PY[playerid],PZ[playerid],Role[playerid]==3 ? 85.0:132.0,8);}
    if(hittype==BULLET_HIT_TYPE_PLAYER && hitid>=0 && hitid<MAX_PLAYERS && Auth[hitid] && !FriendlyFire) return 0;
    return 1;
}

stock bool:ToggleAlarm(playerid) {
    if(DownUntil[playerid] || GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0) return false;
    new v=NearestVehicle(playerid);if(v==INVALID_VEHICLE_ID || VDead[v] || (!HasCarKey(playerid,v) || VehicleInWorkshop(v))) return false;
    new engine,lights,alarm,doors,bonnet,boot,objective;GetVehicleParamsEx(v,engine,lights,alarm,doors,bonnet,boot,objective);alarm=alarm==1 ? 0:1;
    SetVehicleParamsEx(v,engine,lights,alarm,doors,bonnet,boot,objective);AlarmUntil[v]=alarm ? gettime()+45:0;return true;
}
