new LWResidentActors[24],Text3D:LWResidentLabels[24],LWResidentVisualHash=-1;
stock bool:LivingLoad() {
    if(Scalar("SELECT version FROM lws_meta WHERE id=1;")!=1){
        FailClosed("Unsupported living-world extension");
        return false;
    }
    LivingReady=true;
    for(new p;p<MAX_PLAYERS;p++){
        LWRaidSite[p]=-1;
        LWRaidSearch[p]=-1;
        LWPreview[p]=INVALID_OBJECT_ID;
        LWRaidDoor[p]=INVALID_OBJECT_ID;
    }
    for(new i;i<24;i++){
        LWResidentActors[i]=INVALID_ACTOR_ID;
        LWResidentLabels[i]=Text3D:INVALID_3DTEXT_ID;
    }
    if(!LivingRefresh()||!HordeRefresh()||!EditorLoadWorld())return false;
    StoryRefresh();
    ConvoyLoad();
    LivingResidentVisuals();
    for(new c;c<CAMP_COUNT;c++) CampTierScene(c,LWTier[c]);
    for(new site;site<4;site++){
        new label[320];
        format(label,sizeof label,"%s\nAlt — войти, M — планшет",LWRaidNames[site]);
        RussianLabel(label,0xD5BD86FF,LWRaidEntry[site][0],LWRaidEntry[site][1],LWRaidEntry[site][2]+1.5,35.0,0);
    }
    return true;
}
stock LivingResidentVisuals() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT id,camp,job,remaining,ready FROM lws_residents ORDER BY camp,id LIMIT 24;");
    if(!r)return 0;
    new hash=17+LWTier[0]+LWTier[1]*7+LWTier[2]*31;
    for(new i,n=DB_GetRowCount(r);i<n;i++){
        hash=hash*31+DB_GetFieldInt(r,0)*7+DB_GetFieldInt(r,2)*3+DB_GetFieldInt(r,4)+(DB_GetFieldInt(r,3)>0?1:0);
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    if(hash==LWResidentVisualHash)return 1;
    LWResidentVisualHash=hash;
    for(new i;i<24;i++){
        if(IsValidActor(LWResidentActors[i]))DestroyActor(LWResidentActors[i]);
        if(IsValid3DTextLabel(LWResidentLabels[i]))Delete3DTextLabel(LWResidentLabels[i]);
        LWResidentActors[i]=INVALID_ACTOR_ID;
        LWResidentLabels[i]=Text3D:INVALID_3DTEXT_ID;
    }
    r=DB_ExecuteQuery(Database,"SELECT id,camp,job,remaining,ready FROM lws_residents ORDER BY camp,id LIMIT 24;");
    if(!r)return 0;
    new placed[3];
    for(new i,n=DB_GetRowCount(r);i<n;i++){
        new c=DB_GetFieldInt(r,1),job=DB_GetFieldInt(r,2),remain=DB_GetFieldInt(r,3),ready=DB_GetFieldInt(r,4);
        if(!remain||ready||job==3){
            new slot=placed[c]++,Float:x=CampPos[c][0]-8.0+float(slot%4)*5.0,Float:y=CampPos[c][1]+7.0+float(slot/4)*3.0;
            LWResidentActors[i]=CreateActor(job==4?274:job==3?287:job==2?162:73,x,y,CampPos[c][2],180.0);
            SetActorInvulnerable(LWResidentActors[i],true);
            new text[320];
            format(text,sizeof text,"Житель №%d\n%s · M — поселение",DB_GetFieldInt(r,0),ready?"Задание выполнено":"Свободен");
            LWResidentLabels[i]=RussianLabel(text,0xAFC5D5FF,x,y,CampPos[c][2]+1.0,20.0,0);
        }
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    return 1;
}
stock LivingMarks(p) {
    EditorMarks(p);RoadCacheMarks(p);
    if(LWConvoyVehicle!=INVALID_VEHICLE_ID&&IsValidVehicle(LWConvoyVehicle)){
        new Float:x,Float:y,Float:z;
        GetVehiclePos(LWConvoyVehicle,x,y,z);
        SetPlayerMapIcon(p,64,x,y,z,0,0xE5B064FF,MAPICON_GLOBAL);
    }
    else RemovePlayerMapIcon(p,64);
    for(new h;h<3;h++)SetPlayerMapIcon(p,60+h,LWHordePos[h][0],LWHordePos[h][1],LWHordePos[h][2],19,0xD78961FF,MAPICON_GLOBAL);
    for(new site;site<4;site++)SetPlayerMapIcon(p,50+site,LWRaidEntry[site][0],LWRaidEntry[site][1],LWRaidEntry[site][2],site==3?6:22,0xD5BD86FF,MAPICON_GLOBAL);
}
stock LivingTick(seconds) {
    if(!LivingReady||!Healthy)return 0;
    if(LivingHumans()){
        for(new c;c<3;c++){
            new q[180];
            format(q,sizeof q,"SELECT count(*) FROM bases WHERE id=%d AND power=1 AND fuel>0;",c+1);
            if(Scalar(q)>0){
                LWHeat[c]+=2;
                if(LWHeat[c]>100)LWHeat[c]=100;
            }
        }
    }
    LivingCampTick(seconds);
    HordeTick(seconds);
    RaidTick(seconds);
    ConvoyTick(seconds);
    StoryAdvance();
    LivingResidentVisuals();
    for(new c;c<CAMP_COUNT;c++) CampTierScene(c,LWTier[c]);
    for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p]&&!IsPlayerNPC(p))LivingMarks(p);
    return 1;
}
stock LivingPlayerSpawn(p) {
    EditorCancel(p);
    LivingMarks(p);
    if(RaidCurrent(p)>=0)RaidShow(p);
}
stock LivingPlayerExit(p) {
    EditorCancel(p);
    RaidHide(p);
    LWInputKind[p]=0;
}
stock LivingDeathPosition(p,&Float:x,&Float:y,&Float:z) {
    new site=RaidCurrent(p);
    if(site>=0){
        x=LWRaidEntry[site][0];
        y=LWRaidEntry[site][1];
        z=LWRaidEntry[site][2];
    }
    RaidHide(p);
    EditorCancel(p);
}
stock LivingShutdown() {
    if(!LivingReady||!Healthy)return 0;
    ConvoySave();
    for(new s;s<ZCOUNT;s++)if(ZDomain[s]==2&&NPC_IsValid(Zombie[s]))RaidGuardSave(s);
    return 1;
}
