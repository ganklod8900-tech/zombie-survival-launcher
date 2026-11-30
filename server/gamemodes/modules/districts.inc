new const Float:DistrictPos[3][3]={{1350.0,-1640.0,13.5},{-1680.0,80.0,3.5},{2200.0,1665.0,11.0}};
new DistrictThreat[3],DistrictPower[3],DistrictDefense[3];
new DistrictLamp[3],Text3D:DistrictLabel[3];
stock DistrictAt(Float:x,Float:y,Float:z) {
    for(new d;d<3;d++) if((x-DistrictPos[d][0])*(x-DistrictPos[d][0])+(y-DistrictPos[d][1])*(y-DistrictPos[d][1])+(z-DistrictPos[d][2])*(z-DistrictPos[d][2])<8100.0) return d;
    return -1;
}
stock SafeDistrict(playerid) {
    if(GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0) return -1;
    new Float:x,Float:y,Float:z;GetPlayerPos(playerid,x,y,z);new d=DistrictAt(x,y,z);
    return d>=0 && DistrictPower[d] && DistrictDefense[d]>0 ? d:-1;
}
stock bool:LoadDistricts(bool:first=false) {
    if(first) for(new d;d<3;d++) {DistrictLamp[d]=INVALID_OBJECT_ID;DistrictLabel[d]=Text3D:INVALID_3DTEXT_ID;}
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT id,threat,powered,defense FROM districts ORDER BY id;");
    if(!r || DB_GetRowCount(r)!=3) {if(r) DB_FreeResultSet(r);FailClosed("district state");return false;}
    for(new i;i<3;i++) {
        new d=DB_GetFieldInt(r,0);DistrictThreat[d]=DB_GetFieldInt(r,1);DistrictPower[d]=DB_GetFieldInt(r,2);DistrictDefense[d]=DB_GetFieldInt(r,3);
        if(DistrictLabel[d]!=Text3D:INVALID_3DTEXT_ID) Delete3DTextLabel(DistrictLabel[d]);
        new label[120];format(label,sizeof label,"DISTRICT %d | threat %d | defense %d | /district",d,DistrictThreat[d],DistrictDefense[d]);DistrictLabel[d]=Create3DTextLabel(label,COLOR,DistrictPos[d][0],DistrictPos[d][1],DistrictPos[d][2]+2.0,60.0,0);
        if(DistrictPower[d] && DistrictLamp[d]==INVALID_OBJECT_ID) DistrictLamp[d]=CreateObject(1294,DistrictPos[d][0]+5.0,DistrictPos[d][1],DistrictPos[d][2]+1.0,0,0,0);
        if(!DistrictPower[d] && DistrictLamp[d]!=INVALID_OBJECT_ID) {DestroyObject(DistrictLamp[d]);DistrictLamp[d]=INVALID_OBJECT_ID;}
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);return true;
}
stock bool:DistrictAction(playerid,d,const action[],bool:checkPlace=true) {
    if(d<0 || d>=3 || DownUntil[playerid] || (checkPlace && (GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0 || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || !IsPlayerInRangeOfPoint(playerid,6.0,DistrictPos[d][0],DistrictPos[d][1],DistrictPos[d][2]))) || !BeginPlayer(playerid)) return false;
    new q[450];
    if(!strcmp(action,"claim",true)) {
        if(checkPlace && DistrictNPCCount(d)>0) return Rollback();
        format(q,sizeof q,"UPDATE districts SET powered=1,defense=100,next_decay=%d WHERE id=%d AND threat=0 AND powered=0;",gettime()+300,d);
        if(!SQL(q) || Scalar("SELECT changes();")!=1 || !Spend(playerid,7,2) || !Spend(playerid,4,1) || !Spend(playerid,6,2)) return Rollback();
    }else if(!strcmp(action,"defend",true)) {
        format(q,sizeof q,"UPDATE districts SET defense=MIN(100,defense+30) WHERE id=%d AND powered=1 AND defense<100;",d);
        if(!SQL(q) || Scalar("SELECT changes();")!=1 || !Spend(playerid,5,2) || !Spend(playerid,6,1)) return Rollback();
    }else if(!strcmp(action,"home",true)) {
        format(q,sizeof q,"SELECT count(*) FROM districts WHERE id=%d AND powered=1 AND defense>0;",d);if(Scalar(q)!=1) return Rollback();
        format(q,sizeof q,"INSERT OR REPLACE INTO character_home(account_id,district_id) VALUES(%d,%d);",Account[playerid],d);if(!SQL(q)) return Rollback();
    }else if(!strcmp(action,"rest",true)) {
        format(q,sizeof q,"SELECT count(*) FROM districts WHERE id=%d AND powered=1 AND defense>0;",d);
        if(HP[playerid]>=100.0 || Scalar(q)!=1 || !Spend(playerid,0,1) || !Spend(playerid,1,1)) return Rollback();
        format(q,sizeof q,"UPDATE characters SET health=100 WHERE account_id=%d;",Account[playerid]);if(!SQL(q)) return Rollback();
    }else return Rollback();
    new details[96];format(details,sizeof details,"district=%d;action=%s",d,action);if(!CommitPlayer(playerid,"district",details)) return Rollback();
    if(!strcmp(action,"rest",true)) {HP[playerid]=100.0;if(Spawned[playerid]) SetPlayerHealth(playerid,100.0);}
    LoadDistricts();return true;
}
stock DistrictKill(Float:x,Float:y,Float:z) {
    new d=DistrictAt(x,y,z);if(d<0) return 0;
    new q[200];format(q,sizeof q,"UPDATE districts SET threat=MAX(0,threat-1) WHERE id=%d AND powered=0;",d);
    if(!SQL(q)) return 0;LoadDistricts();return 1;
}
stock DistrictNoise(Float:x,Float:y,Float:z,Float:radius) {
    if(radius<150.0) return 0;new d=DistrictAt(x,y,z);if(d<0) return 0;
    new q[300];format(q,sizeof q,"UPDATE districts SET defense=MAX(0,defense-5),noise_after=%d WHERE id=%d AND powered=1 AND noise_after<=%d;",gettime()+30,d,gettime());return SQL(q);
}
stock TickDistricts(now) {
    new q[500];format(q,sizeof q,"UPDATE districts SET defense=MAX(0,defense-10*MIN(12,1+(%d-next_decay)/300)),next_decay=%d WHERE powered=1 AND next_decay<=%d;",now,now+300,now);
    if(!SQL(q) || !SQL("UPDATE districts SET powered=0,threat=3 WHERE powered=1 AND defense=0;")) return 0;LoadDistricts();return 1;
}
stock DistrictRespawn(playerid) {
    new q[250];format(q,sizeof q,"SELECT district_id FROM character_home JOIN districts ON districts.id=character_home.district_id WHERE account_id=%d AND powered=1 AND defense>0;",Account[playerid]);
    new DBResult:r=DB_ExecuteQuery(Database,q);if(!r) return 0;
    if(DB_GetRowCount(r)>0) {new d=DB_GetFieldInt(r,0);PX[playerid]=DistrictPos[d][0];PY[playerid]=DistrictPos[d][1];PZ[playerid]=DistrictPos[d][2];}
    DB_FreeResultSet(r);return 1;
}
stock ShowDistricts(playerid) {
    for(new d;d<3;d++) {new msg[140];format(msg,sizeof msg,"District %d: threat %d | power %d | defense %d | %.0f %.0f | /district claim|defend|home|rest %d",d,DistrictThreat[d],DistrictPower[d],DistrictDefense[d],DistrictPos[d][0],DistrictPos[d][1],d);SendClientMessage(playerid,COLOR,msg);SetPlayerMapIcon(playerid,20+d,DistrictPos[d][0],DistrictPos[d][1],DistrictPos[d][2],DistrictPower[d] ? 31:19,COLOR,MAPICON_GLOBAL);}
}
