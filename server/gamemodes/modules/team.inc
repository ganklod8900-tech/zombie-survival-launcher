new AidTarget[MAX_PLAYERS],AidKind[MAX_PLAYERS],AidGeneration[MAX_PLAYERS],AidStarted[MAX_PLAYERS],AidSeconds[MAX_PLAYERS];
new CarriedBy[MAX_PLAYERS];
stock ResetTeam(playerid) {
    AidTarget[playerid]=INVALID_PLAYER_ID;
    CarriedBy[playerid]=INVALID_PLAYER_ID;
    for(new p;p<MAX_PLAYERS;p++) {if(CarriedBy[p]==playerid) CarriedBy[p]=INVALID_PLAYER_ID;if(AidTarget[p]==playerid) AidTarget[p]=INVALID_PLAYER_ID;}
}
stock bool:TeamNear(helper,target,Float:range=3.0) {
    if(helper<0 || helper>=MAX_PLAYERS || target<0 || target>=MAX_PLAYERS || helper==target || !Auth[helper] || !Auth[target] || !Spawned[helper] || !Spawned[target] || GetPlayerVirtualWorld(helper)!=GetPlayerVirtualWorld(target) || GetPlayerInterior(helper)!=GetPlayerInterior(target)) return false;
    new Float:x,Float:y,Float:z;GetPlayerPos(target,x,y,z);return IsPlayerInRangeOfPoint(helper,range,x,y,z);
}
stock bool:KnockDown(playerid) {
    if(DownUntil[playerid]) return false;
    DownUntil[playerid]=gettime()+90;HP[playerid]=10.0;ResetTeam(playerid);Search[playerid]=-1;RepairTarget[playerid]=0;
    if(!SavePlayer(playerid)) return false;
    if(Spawned[playerid]) {RemovePlayerFromVehicle(playerid);TogglePlayerControllable(playerid,false);ApplyAnimation(playerid,"PED","KO_shot_front",4.1,false,false,false,true,0,SYNC_ALL);SetPlayerArmour(playerid,Armour[playerid]);SetPlayerHealth(playerid,10.0);RussianChat(playerid,BAD,"Ты тяжело ранен. Напарник может помочь в течение 90 секунд. Переподключение не сбрасывает таймер.");}
    return true;
}
stock bool:FieldCarTreatment(helper,target) {
    new v=GetPlayerVehicleID(helper);
    return v>0 && v<MAX_VEHICLES && VehicleID[v] && (VFieldBuild[v]==5 || ModMedic(v)) && GetPlayerVehicleID(target)==v && CarStopped(v);
}
stock bool:AidApply(helper,target,kind,bool:checkRange=true) {
    if(helper<0 || helper>=MAX_PLAYERS || target<0 || target>=MAX_PLAYERS || helper==target || !Auth[helper] || !Auth[target] || Account[helper]==Account[target] || DownUntil[helper] || (kind!=0 && kind!=1) || (checkRange && !TeamNear(helper,target))) return false;
    if((kind==0 && DownUntil[target]<=gettime()) || (kind==1 && !Bleeding[target]) || !BeginPlayer(helper)) return false;
    if(!Snapshot(target) || !Spend(helper,kind==0 ? 2:10,1)) return Rollback();
    new Float:health=kind==0 ? (Role[helper]==1 ? 50.0:30.0):HP[target]+5.0;health+=3.0*float(LivingRank(helper,0))+(FieldCarTreatment(helper,target)?8.0:0.0);if(health>100.0) health=100.0;
    new q[300];format(q,sizeof q,"UPDATE characters SET health=%.3f WHERE account_id=%d;",health,Account[target]);if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE character_wounds SET bleeding=0 WHERE account_id=%d;",Account[target]);if(!SQL(q)) return Rollback();
    if(kind==0) {format(q,sizeof q,"UPDATE character_coop SET down_until=0 WHERE account_id=%d;",Account[target]);if(!SQL(q)) return Rollback();}
    new details[96];format(details,sizeof details,"target=%d;kind=%d",Account[target],kind);
    if(!StageXP(helper,2,10) || (kind==0 && checkRange && !FieldAidStage(helper,target)) || !CommitPlayer(helper,"team_aid",details)) return Rollback();
    Revision[target]++;HP[target]=health;Bleeding[target]=false;AcceptXP(helper,2,10);
    if(kind==0) {DownUntil[target]=0;CarriedBy[target]=INVALID_PLAYER_ID;if(Spawned[target]) {TogglePlayerControllable(target,true);ApplyAnimation(target,"PED","IDLE_stance",4.1,false,false,false,false,1,SYNC_ALL);ClearAnimations(target,SYNC_ALL);}}
    if(Spawned[target]) SetPlayerHealth(target,health);return true;
}
stock bool:BeginAid(helper,target,kind) {
    if(!TeamNear(helper,target) || DownUntil[helper] || (GetPlayerState(helper)!=PLAYER_STATE_ONFOOT && !FieldCarTreatment(helper,target)) || (kind!=0 && kind!=1) || (kind==0 && DownUntil[target]<=gettime()) || (kind==1 && !Bleeding[target])) return false;
    AidTarget[helper]=target;AidKind[helper]=kind;AidGeneration[helper]=Generation[target];AidStarted[helper]=gettime();AidSeconds[helper]=Role[helper]==1 ? 4:8;
    RussianChat(helper,COLOR,"Помощь начата. Оставайся пешком в пределах 3 метров. Урон прервёт действие.");return true;
}
stock bool:CarryPlayer(helper,target,bool:load=false) {
    if(!TeamNear(helper,target) || DownUntil[helper] || DownUntil[target]<=gettime() || GetPlayerState(helper)!=PLAYER_STATE_ONFOOT || (CarriedBy[target]!=INVALID_PLAYER_ID && CarriedBy[target]!=helper)) return false;
    for(new p;p<MAX_PLAYERS;p++) if(p!=target && CarriedBy[p]==helper) return false;
    if(!load) {if(GetPlayerState(target)!=PLAYER_STATE_ONFOOT) return false;CarriedBy[target]=helper;return true;}
    new v=NearestVehicle(helper);if(v==INVALID_VEHICLE_ID || VDead[v] || !CarAccess(helper,v)) return false;
    new Float:x,Float:y,Float:z;GetVehicleVelocity(v,x,y,z);if(x*x+y*y+z*z>0.01) return false;
    for(new seat=1,seats=GetVehicleSeats(GetVehicleModel(v));seat<=seats && seat<=7;seat++) {
        new bool:used=false;
        for(new p;p<MAX_PLAYERS;p++) if(IsPlayerConnected(p) && GetPlayerVehicleID(p)==v && GetPlayerVehicleSeat(p)==seat) {used=true;}
        if(!used && PutPlayerInVehicle(target,v,seat)) {CarriedBy[target]=INVALID_PLAYER_ID;return true;}
    }
    return false;
}
stock DropCarried(helper) {for(new p;p<MAX_PLAYERS;p++) if(CarriedBy[p]==helper) CarriedBy[p]=INVALID_PLAYER_ID;}
stock TickTeam(playerid) {
    if(DownUntil[playerid]) {
        if(DownUntil[playerid]<=gettime()) {SetPlayerHealth(playerid,0.0);return 0;}
        if(CarriedBy[playerid]!=INVALID_PLAYER_ID) {new carrier=CarriedBy[playerid];if(!Auth[carrier] || !Spawned[carrier] || DownUntil[carrier] || GetPlayerState(carrier)!=PLAYER_STATE_ONFOOT || !TeamNear(carrier,playerid,8.0)) CarriedBy[playerid]=INVALID_PLAYER_ID;else {new Float:x,Float:y,Float:z;GetPlayerPos(carrier,x,y,z);SetPlayerPos(playerid,x+0.6,y,z);}}
        HudUpdate(playerid);return 0;
    }
    new target=AidTarget[playerid];if(target!=INVALID_PLAYER_ID) {
        if(Generation[target]!=AidGeneration[playerid] || !TeamNear(playerid,target) || (GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT && !FieldCarTreatment(playerid,target))) AidTarget[playerid]=INVALID_PLAYER_ID;
        else if(gettime()-AidStarted[playerid]>=AidSeconds[playerid]) {AidTarget[playerid]=INVALID_PLAYER_ID;Message(playerid,AidApply(playerid,target,AidKind[playerid]));}
    }
    return 1;
}
stock bool:DeathConsequences(playerid,bool:record=false,Float:deathX=0.0,Float:deathY=0.0,Float:deathZ=0.0) {
    DownUntil[playerid]=0;ResetTeam(playerid);
    new loss=(Cash[playerid]/100)*DeathCash+((Cash[playerid]%100)*DeathCash)/100;
    if(!BeginPlayer(playerid)) return false;
    new q[256];format(q,sizeof q,"UPDATE characters SET cash=cash-%d WHERE account_id=%d;",loss,Account[playerid]);if(!SQL(q)) return Rollback();
    if(record) {if(!StageDeathTrace(playerid,deathX,deathY,deathZ)) return Rollback();}
    else if(DeathBag) {format(q,sizeof q,"DELETE FROM vehicle_spares WHERE account_id=%d;",Account[playerid]);if(!SQL(q)) return Rollback();format(q,sizeof q,"DELETE FROM lockpick_tools WHERE account_id=%d;",Account[playerid]);if(!SQL(q)) return Rollback();format(q,sizeof q,"DELETE FROM inventory WHERE account_id=%d;",Account[playerid]);if(!SQL(q)) return Rollback();format(q,sizeof q,"DELETE FROM battery_packs WHERE account_id=%d;",Account[playerid]);if(!SQL(q)) return Rollback();}
    format(q,sizeof q,"DELETE FROM lws_raid_members WHERE account_id=%d;",Account[playerid]);if(!SQL(q))return Rollback();
    new details[96];format(details,sizeof details,"cash_lost=%d;bag_lost=%d",loss,DeathBag);if(!CommitPlayer(playerid,"death",details)) return Rollback();Cash[playerid]-=loss;return true;
}
