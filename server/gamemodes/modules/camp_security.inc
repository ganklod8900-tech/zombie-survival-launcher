new CampIntegrity[CAMP_COUNT],bool:CampLit[CAMP_COUNT];
new CampLamp[CAMP_COUNT],bool:CampSecurityLoaded;
new CampTierShown[CAMP_COUNT],CampTierProps[CAMP_COUNT][6];

stock bool:LoadCampSecurity() {
    if(!CampSecurityLoaded) for(new i;i<CAMP_COUNT;i++) CampLamp[i]=INVALID_OBJECT_ID;
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT camp,integrity,lit FROM camp_security ORDER BY camp;");
    if(!r) return false;
    if(DB_GetRowCount(r)!=CAMP_COUNT) {DB_FreeResultSet(r);return false;}
    for(new i;i<CAMP_COUNT;i++) {
        new c=DB_GetFieldInt(r,0);
        CampIntegrity[c]=DB_GetFieldInt(r,1);
        CampLit[c]=DB_GetFieldInt(r,2)!=0;
        if(CampLit[c] && !IsValidObject(CampLamp[c])) {
            new Float:x=CampPos[c][0]+8.0,Float:y=CampPos[c][1]-CampHalfSize[c][1]+10.0,Float:z;
            if(TerrainWalkable(x,y,z)) CampLamp[c]=CreateObject(1294,x,y,z,0.0,0.0,0.0,180.0);
        } else if(!CampLit[c] && IsValidObject(CampLamp[c])) {DestroyObject(CampLamp[c]);CampLamp[c]=INVALID_OBJECT_ID;}
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);CampSecurityLoaded=true;return true;
}
stock CampTierScene(c,tier) {
    if(tier==CampTierShown[c]) return 1;
    new old=CampTierShown[c];CampTierShown[c]=tier;
    for(new i;i<6;i++) {
        if(old>0 && IsValidObject(CampTierProps[c][i])) DestroyObject(CampTierProps[c][i]);
        CampTierProps[c][i]=INVALID_OBJECT_ID;
    }
    new const models[]={3243,937,2146,1432,1294,964};
    new const Float:offset[][2]={{-18.0,10.0},{-18.0,4.0},{-22.0,7.0},{19.0,10.0},{23.0,13.0},{24.0,5.0}};
    new count=tier>=3 ? 6:tier>=2 ? 3:0;
    for(new i;i<count;i++) {
        new Float:x=CampPos[c][0]+offset[i][0],Float:y=CampPos[c][1]+offset[i][1],Float:z;
        if(!TerrainWalkable(x,y,z) || floatabs(z+0.9-CampPos[c][2])>3.0) continue;
        CampTierProps[c][i]=CreateObject(models[i],x,y,z,0.0,0.0,90.0,175.0);
    }
    return 1;
}
stock bool:CampRepairStage(c) {
    new q[160];format(q,sizeof q,"UPDATE camp_security SET integrity=100,lit=1 WHERE camp=%d;",c);
    return SQL(q) && Scalar("SELECT changes();")==1;
}
stock bool:CampSpawnReady(c) {
    return !LivingReady || (LWDefense[c]>0 && CampIntegrity[c]>0 && LWHordeState[c]!=2);
}
stock CampSiegeWear(c,strength) {
    if(c<0 || c>=CAMP_COUNT || CampIntegrity[c]==0 || strength<=0) return 1;
    new q[240];
    format(q,sizeof q,"UPDATE camp_security SET lit=CASE WHEN integrity<=%d THEN 0 ELSE lit END,integrity=MAX(0,integrity-%d) WHERE camp=%d;",strength,strength,c);
    if(!SQL(q)) return 0;
    // Part of HordeTick's transaction. Its refresh reads the committed values.
    return 1;
}
