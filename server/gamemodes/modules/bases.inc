#define STRUCTURES 64
new const Float:BasePos[3][3]={{2495.0,-1687.0,13.5},{-2105.0,-2480.0,30.6},{2025.0,1007.0,10.8}};
new StructureDB[STRUCTURES], StructureObject[STRUCTURES], Float:StructureHP[STRUCTURES];
new Float:StructurePos[STRUCTURES][3];
new GeneratorObject[3],LampObject[3],bool:BasePowered[3],Float:BaseFuel[3];
stock NearBase(playerid) {
    if(GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0) return 0;
    for(new i;i<3;i++) if(IsPlayerInRangeOfPoint(playerid,35.0,BasePos[i][0],BasePos[i][1],BasePos[i][2])) return i+1;
    return 0;
}
stock RefreshGenerators() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT id,generator,power,fuel FROM bases ORDER BY id;");
    for(new i;i<3 && i<DB_GetRowCount(r);i++) {
        new built=DB_GetFieldInt(r,1),on=GridOff ? 0:DB_GetFieldInt(r,2); new Float:fuel=DB_GetFieldFloat(r,3);
        BasePowered[i]=built!=0 && DB_GetFieldInt(r,2)!=0 && fuel>0.0;BaseFuel[i]=fuel;
        if(built && GeneratorObject[i]==INVALID_OBJECT_ID) GeneratorObject[i]=CreateObject(929,BasePos[i][0]+6,BasePos[i][1]+3,BasePos[i][2]-0.7,0,0,0);
        if(on && fuel>0.0 && LampObject[i]==INVALID_OBJECT_ID) LampObject[i]=CreateObject(1294,BasePos[i][0]+7,BasePos[i][1],BasePos[i][2]+1.0,0,0,0);
        if((!on || fuel<=0.0) && LampObject[i]!=INVALID_OBJECT_ID) { DestroyObject(LampObject[i]); LampObject[i]=INVALID_OBJECT_ID; }
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
}
stock LoadBases() {
    for(new i;i<3;i++) { GeneratorObject[i]=INVALID_OBJECT_ID; LampObject[i]=INVALID_OBJECT_ID; RussianLabel("Убежище\nСклад, строительство и генератор",COLOR,BasePos[i][0],BasePos[i][1],BasePos[i][2]+1.5,35.0,0); }
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT * FROM structures WHERE hp>0 ORDER BY id LIMIT 64;");
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        StructureDB[i]=DB_GetFieldIntByName(r,"id"); StructureHP[i]=DB_GetFieldFloatByName(r,"hp");
        StructurePos[i][0]=DB_GetFieldFloatByName(r,"x"); StructurePos[i][1]=DB_GetFieldFloatByName(r,"y"); StructurePos[i][2]=DB_GetFieldFloatByName(r,"z");
        StructureObject[i]=CreateObject(DB_GetFieldIntByName(r,"kind")==0 ? 1228:1459,StructurePos[i][0],StructurePos[i][1],StructurePos[i][2],0,0,DB_GetFieldFloatByName(r,"angle"));
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r); RefreshGenerators();
}
stock bool:Build(playerid,bool:metal) {
    new base=NearBase(playerid); if(!base || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT) return false;
    new slot=-1;
    for(new i;i<STRUCTURES;i++) if(!StructureDB[i] || StructureHP[i]<=0.0) { slot=i; break; }
    if(slot<0 || !BeginPlayer(playerid)) return false;
    if(!Spend(playerid,5,metal ? 1:3) || !Spend(playerid,6,metal ? 4:1)) return Rollback();
    Capture(playerid);
    new Float:x=PX[playerid]-floatsin(PA[playerid],degrees)*3.0,Float:y=PY[playerid]+floatcos(PA[playerid],degrees)*3.0,Float:z=PZ[playerid]-0.8;
    new q[400]; format(q,sizeof q,"INSERT INTO structures(base_id,kind,x,y,z,angle,hp) VALUES(%d,%d,%.5f,%.5f,%.5f,%.4f,%d);",base,_:metal,x,y,z,PA[playerid],(metal ? 250:100)+20*LivingRank(playerid,3));
    if(!SQL(q)) return Rollback(); new id=Scalar("SELECT last_insert_rowid();");
    if(!StageXP(playerid,1,8) || !CommitPlayer(playerid,"build")) return false;
    AcceptXP(playerid,1,8);
    StructureDB[slot]=id; StructureHP[slot]=metal ? 250.0:100.0; StructurePos[slot][0]=x; StructurePos[slot][1]=y; StructurePos[slot][2]=z;
    StructureObject[slot]=CreateObject(metal ? 1459:1228,x,y,z,0,0,PA[playerid]); return true;
}
stock bool:GeneratorAction(playerid,const action[]) {
    new base=NearBase(playerid); if(!base || !BeginPlayer(playerid)) return false;
    new award;
    new q[300]; format(q,sizeof q,"SELECT generator FROM bases WHERE id=%d;",base); new built=Scalar(q);
    if(!strcmp(action,"build",true)) {
        if(built || ItemQty(playerid,8)<1 || !Spend(playerid,7,3) || !Spend(playerid,6,4)) return Rollback();
        award=20;
        format(q,sizeof q,"UPDATE bases SET generator=1 WHERE id=%d;",base);
    } else if(!strcmp(action,"fuel",true)) {
        format(q,sizeof q,"SELECT CAST(fuel AS INTEGER) FROM bases WHERE id=%d;",base);
        if(!built || Scalar(q)>=100 || !Spend(playerid,4,1)) return Rollback();
        format(q,sizeof q,"UPDATE bases SET fuel=MIN(100,fuel+25) WHERE id=%d;",base);
    } else if(!strcmp(action,"toggle",true)) {
        if(!built) return Rollback();
        format(q,sizeof q,"UPDATE bases SET power=CASE WHEN fuel>0 THEN 1-power ELSE 0 END WHERE id=%d;",base);
    } else return Rollback();
    if(!SQL(q) || (award>0 && !StageXP(playerid,1,award)) || !CommitPlayer(playerid,"generator")) return Rollback();
    if(award>0) AcceptXP(playerid,1,award);
    RefreshGenerators();BlackoutRefresh();return true;
}
