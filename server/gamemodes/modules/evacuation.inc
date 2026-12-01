new const Float:EvacPos[3]={1790.0,-2500.0,13.5};
new EvacCycle=1,EvacState,EvacProgress,EvacDeadline,EvacFuel,EvacParts,EvacMedkits;
new EvacVehicle=INVALID_VEHICLE_ID,Text3D:EvacLabel=Text3D:INVALID_3DTEXT_ID;
stock bool:EvacNear(playerid,Float:range=8.0) {return GetPlayerInterior(playerid)==0 && GetPlayerVirtualWorld(playerid)==0 && IsPlayerInRangeOfPoint(playerid,range,EvacPos[0],EvacPos[1],EvacPos[2]);}
stock bool:LoadEvacuation() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT cycle,state,progress,deadline,fuel,parts,medkits FROM evacuation WHERE id=1;");if(!r || DB_GetRowCount(r)!=1) {if(r) DB_FreeResultSet(r);FailClosed("evacuation state");return false;}
    EvacCycle=DB_GetFieldInt(r,0);EvacState=DB_GetFieldInt(r,1);EvacProgress=DB_GetFieldInt(r,2);EvacDeadline=DB_GetFieldInt(r,3);EvacFuel=DB_GetFieldInt(r,4);EvacParts=DB_GetFieldInt(r,5);EvacMedkits=DB_GetFieldInt(r,6);DB_FreeResultSet(r);
    if(EvacLabel!=Text3D:INVALID_3DTEXT_ID) Delete3DTextLabel(EvacLabel);
    EvacLabel=Create3DTextLabel("TEAM EVACUATION /evac | fuel 6 + parts 6 + medkits 4",COLOR,EvacPos[0],EvacPos[1],EvacPos[2]+2,100,0);
    if(EvacState==2 && EvacDeadline>gettime() && EvacVehicle==INVALID_VEHICLE_ID) {EvacVehicle=CreateVehicle(487,EvacPos[0]+6,EvacPos[1],EvacPos[2]+1,0,-1,-1,-1);if(EvacVehicle!=INVALID_VEHICLE_ID) SetVehicleParamsEx(EvacVehicle,0,1,0,1,0,0,1);}
    if((EvacState!=2 || EvacDeadline<=gettime()) && EvacVehicle!=INVALID_VEHICLE_ID) {DestroyVehicle(EvacVehicle);EvacVehicle=INVALID_VEHICLE_ID;}
    return true;
}
stock bool:EvacDonate(playerid,item,count,bool:checkPlace=true) {
    if((item!=4 && item!=7 && item!=2) || count<1 || count>6 || DownUntil[playerid] || (checkPlace && (!EvacNear(playerid) || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) || !BeginPlayer(playerid)) return false;
    new column[12];if(item==4) column="fuel";else if(item==7) column="parts";else column="medkits";
    new limit=item==2 ? 4:6,q[400];
    format(q,sizeof q,"UPDATE evacuation SET %s=%s+%d WHERE id=1 AND state=0 AND %s+%d<=%d;",column,column,count,column,count,limit);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !Spend(playerid,item,count)) return Rollback();
    format(q,sizeof q,"INSERT OR IGNORE INTO evac_members(cycle,account_id) SELECT cycle,%d FROM evacuation WHERE id=1;",Account[playerid]);if(!SQL(q) || !CommitPlayer(playerid,"evac_donate")) return Rollback();LoadEvacuation();return true;
}
stock bool:EvacCall(playerid,bool:checkPlace=true) {
    if(DownUntil[playerid] || (checkPlace && (!EvacNear(playerid) || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) || !BeginPlayer(playerid)) return false;
    if(Scalar("SELECT CAST(value AS INTEGER) FROM world_state WHERE key='relay_until';")<=gettime()) return Rollback();
    new q[400];format(q,sizeof q,"UPDATE evacuation SET state=1,progress=0,deadline=%d WHERE id=1 AND state=0 AND fuel=6 AND parts=6 AND medkits=4;",gettime()+600);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    format(q,sizeof q,"INSERT OR IGNORE INTO evac_members(cycle,account_id) SELECT cycle,%d FROM evacuation WHERE id=1;",Account[playerid]);if(!SQL(q) || !CommitPlayer(playerid,"evac_call")) return Rollback();LoadEvacuation();return true;
}
stock bool:EvacJoin(playerid,bool:checkPlace=true) {
    if(DownUntil[playerid] || (checkPlace && !EvacNear(playerid,40.0)) || !BeginPlayer(playerid)) return false;
    new q[400];format(q,sizeof q,"INSERT OR IGNORE INTO evac_members(cycle,account_id) SELECT cycle,%d FROM evacuation WHERE id=1 AND state IN(1,2) AND deadline>%d;",Account[playerid],gettime());
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !CommitPlayer(playerid,"evac_join")) return Rollback();return true;
}
stock bool:EvacBoard(playerid,bool:checkPlace=true) {
    if(checkPlace) {new Float:health;if(EvacVehicle==INVALID_VEHICLE_ID || !GetVehicleHealth(EvacVehicle,health) || health<300.0) return false;}
    if(DownUntil[playerid] || (checkPlace && (!EvacNear(playerid,12.0) || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) || !BeginPlayer(playerid)) return false;
    new q[500];format(q,sizeof q,"UPDATE evac_members SET rewarded=1 WHERE account_id=%d AND rewarded=0 AND cycle=(SELECT cycle FROM evacuation WHERE id=1 AND state=2 AND deadline>%d);",Account[playerid],gettime());
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    format(q,sizeof q,"UPDATE characters SET cash=cash+500,x=2495,y=-1687,z=13.5,interior=0,world=0 WHERE account_id=%d;",Account[playerid]);if(!SQL(q) || !StageXP(playerid,0,50) || !LivingEvacEvent(playerid) || !CommitPlayer(playerid,"evac_board")) return Rollback();
    Cash[playerid]+=500;AcceptXP(playerid,0,50);PX[playerid]=2495;PY[playerid]=-1687;PZ[playerid]=13.5;Inside[playerid]=0;World[playerid]=0;
    if(Spawned[playerid]) {SetPlayerPos(playerid,PX[playerid],PY[playerid],PZ[playerid]);GivePlayerMoney(playerid,500);}
    return true;
}
stock bool:AdvanceEvacuation(now,bool:occupied) {
    if(!SQL("BEGIN IMMEDIATE;")) return false;new q[500];
    format(q,sizeof q,"UPDATE evacuation SET cycle=cycle+1,state=0,fuel=0,parts=0,medkits=0,progress=0,deadline=0,reset_at=0 WHERE id=1 AND state IN(3,4) AND reset_at<=%d;",now);if(!SQL(q)) return Rollback();
    // Expiry is evaluated before progress: offline time never defends the zone.
    format(q,sizeof q,"UPDATE evacuation SET state=CASE WHEN state=2 AND EXISTS(SELECT 1 FROM evac_members WHERE cycle=evacuation.cycle AND rewarded=1) THEN 3 ELSE 4 END,reset_at=%d WHERE id=1 AND state IN(1,2) AND deadline<=%d;",now+1800,now);if(!SQL(q)) return Rollback();
    if(occupied) {if(!SQL("UPDATE evacuation SET progress=MIN(120,progress+5) WHERE id=1 AND state=1;")) return Rollback();}
    format(q,sizeof q,"UPDATE evacuation SET state=2,deadline=%d WHERE id=1 AND state=1 AND progress>=120;",now+120);if(!SQL(q) || !SQL("COMMIT;")) return Rollback();LoadEvacuation();return true;
}
stock TickEvacuation() {
    new bool:occupied=false;
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && !DownUntil[p] && EvacNear(p,40.0)) {occupied=true;break;}
    if(EvacState==1) EmitNoise(9000,EvacPos[0],EvacPos[1],EvacPos[2],230.0,8);
    return AdvanceEvacuation(gettime(),occupied);
}
stock ShowEvacuation(playerid) {
    new msg[140];format(msg,sizeof msg,"Evac #%d state %d | fuel %d/6 parts %d/6 medkits %d/4 | hold %d/120s | %.0f %.0f",EvacCycle,EvacState,EvacFuel,EvacParts,EvacMedkits,EvacProgress,EvacPos[0],EvacPos[1]);SendClientMessage(playerid,COLOR,msg);
    SendClientMessage(playerid,COLOR,"/evac donate fuel|parts|medkit count; /evac call (needs repaired relay); /evac join; /evac board");SetPlayerMapIcon(playerid,24,EvacPos[0],EvacPos[1],EvacPos[2],5,COLOR,MAPICON_GLOBAL);return 1;
}

stock EvacTransportLost() {
    new q[260];format(q,sizeof q,"UPDATE evacuation SET state=4,reset_at=%d WHERE id=1 AND state=2;",gettime()+1800);if(!SQL(q)) return 0;LoadEvacuation();return 1;
}
