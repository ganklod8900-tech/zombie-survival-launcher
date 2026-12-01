#define FIELD_JOBS 6
new const FieldJobNames[][]={
    "Медпакет из эвакуационного пункта","Восстановить аккумуляторный запас","Груз до прихода орды",
    "Починить ворота и освещение","Разведать маршрут конвоя","Спасти раненого"
};
new const FieldJobKinds[]={1,2,4,0,0,3};
new FieldDiscoveryNear[MAX_PLAYERS],FieldRescueActor=INVALID_ACTOR_ID,FieldRescueCycle;
new Text3D:FieldRescueLabel=Text3D:INVALID_3DTEXT_ID;

stock FieldJobSite(job,cycle,camp) {
    new bool:used[sizeof WorldLocation];
    new preferred=FieldJobKinds[job];
    new rank=(cycle-1)%3,slot=-1;
    for(new pass;pass<=rank;pass++) {
        new Float:best=15000000.0;
        for(new i;i<sizeof WorldLocation;i++) if(RoadCacheActive[i] && !used[i]) {
            new Float:dx=RoadCachePos[i][0]-CampPos[camp][0],Float:dy=RoadCachePos[i][1]-CampPos[camp][1];
            new Float:score=dx*dx+dy*dy+(floatround(WorldLocation[i][3])==preferred ? 0.0:1600000.0);
            if(score<best) {best=score;slot=i;}
        }
        if(slot>=0) used[slot]=true;
    }
    return slot;
}
stock bool:FieldJobRead(job,&cycle,&camp,&site,&progress,&needed,&due,&cooldown) {
    if(job<0 || job>=FIELD_JOBS) return false;
    new q[200];format(q,sizeof q,"SELECT cycle,camp,site,step,needed,due,cooldown FROM field_jobs WHERE id=%d;",job);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || !DB_GetRowCount(r)) {if(r) DB_FreeResultSet(r);return false;}
    cycle=DB_GetFieldInt(r,0);camp=DB_GetFieldInt(r,1);site=DB_GetFieldInt(r,2);
    progress=DB_GetFieldInt(r,3);needed=DB_GetFieldInt(r,4);due=DB_GetFieldInt(r,5);cooldown=DB_GetFieldInt(r,6);
    DB_FreeResultSet(r);return true;
}
stock FieldRescueRefresh() {
    new rCycle,camp,site,progress,needed,due,cooldown;
    if(!FieldJobRead(5,rCycle,camp,site,progress,needed,due,cooldown)) return 0;
    new active=progress==0 && !cooldown && due>gettime();
    if(IsValidActor(FieldRescueActor) && (!active || rCycle!=FieldRescueCycle)) {
        DestroyActor(FieldRescueActor);
        if(IsValid3DTextLabel(FieldRescueLabel)) Delete3DTextLabel(FieldRescueLabel);
        FieldRescueActor=INVALID_ACTOR_ID;FieldRescueLabel=Text3D:INVALID_3DTEXT_ID;
    }
    if(!active || IsValidActor(FieldRescueActor) || site<0 || site>=sizeof WorldLocation) return 1;
    new Float:x=RoadCachePos[site][0]+1.8,Float:y=RoadCachePos[site][1],Float:z;
    if(!TerrainWalkable(x,y,z)) {x=RoadCachePos[site][0];z=RoadCachePos[site][2]-0.7;}
    FieldRescueActor=CreateActor(73,x,y,z+0.7,180.0);
    if(!IsValidActor(FieldRescueActor)) return 1;
    FieldRescueCycle=rCycle;
    SetActorInvulnerable(FieldRescueActor,true);
    FieldRescueLabel=RussianLabel("Выживший · задание отряда",0xA6CEEFFF,x,y,z+1.35,18.0,0);
    return 1;
}
stock FieldJobsTick() {
    new now=gettime(),players=LivingHumans(),q[330];
    for(new job;job<FIELD_JOBS;job++) {
        format(q,sizeof q,"SELECT cycle,due,cooldown FROM field_jobs WHERE id=%d;",job);
        new DBResult:r=DB_ExecuteQuery(Database,q);
        if(!r) return 0;
        new exists=DB_GetRowCount(r),cycle=exists?DB_GetFieldInt(r,0)+1:1;
        new due=exists?DB_GetFieldInt(r,1):0,cooldown=exists?DB_GetFieldInt(r,2):0;
        DB_FreeResultSet(r);
        if(exists && (cooldown>now || (!cooldown && due>now))) continue;
        new camp=(job+cycle-1)%CAMP_COUNT,site=FieldJobSite(job,cycle,camp);
        if(site<0) return 0;
        new needed=job==4 || (job==2 && players>=4) ? 2:1;
        format(q,sizeof q,"INSERT OR REPLACE INTO field_jobs VALUES(%d,%d,%d,%d,0,%d,0,%d);",job,cycle,camp,site,now+(job==2?1200:2400),needed);
        // UPDATE keeps any completion receipts referencing this job.
        if(exists) format(q,sizeof q,"UPDATE field_jobs SET cycle=%d,camp=%d,site=%d,step=0,due=%d,cooldown=0,needed=%d WHERE id=%d;",cycle,camp,site,now+(job==2?1200:2400),needed,job);
        if(!SQL(q)) return 0;
    }
    return FieldRescueRefresh();
}
stock FieldJobWaypoint(job,cycle,camp,site,progress) {
    if(!progress) return site;
    new next=FieldJobSite(job,cycle+1,camp);
    if(next!=site) return next;
    return FieldJobSite(job,cycle+2,camp);
}
stock bool:FieldJobSiteClear(slot,Float:radius) {
    for(new i;i<ZCOUNT;i++) if(ZDomain[i]==0 && NPC_IsValid(Zombie[i]) && !NPC_IsDead(Zombie[i])) {
        new Float:x,Float:y,Float:z;
        NPC_GetPos(Zombie[i],x,y,z);
        new Float:dx=x-RoadCachePos[slot][0],Float:dy=y-RoadCachePos[slot][1];
        if(dx*dx+dy*dy<radius*radius && floatabs(z-RoadCachePos[slot][2])<6.0) return false;
    }
    return true;
}
stock bool:FieldJobVisit(p,job,expected,bool:place=true) {
    new cycle,camp,site,progress,needed,due,cooldown;
    if(job==3 || !FieldJobRead(job,cycle,camp,site,progress,needed,due,cooldown) ||
       expected!=cycle || cooldown || due<=gettime() || progress>=needed || DownUntil[p]) return false;
    new slot=FieldJobWaypoint(job,cycle,camp,site,progress);
    if(slot<0 || (place && (GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0 ||
        GetPlayerState(p)!=PLAYER_STATE_ONFOOT ||
        !IsPlayerInRangeOfPoint(p,4.0,RoadCachePos[slot][0],RoadCachePos[slot][1],RoadCachePos[slot][2])))) {
        if(place) HudNotice(p,"Доберись до отмеченной точки и встань у ящика.");
        return false;
    }
    if(place && (job==2 || job==4) && !FieldJobSiteClear(slot,job==2 ? 24.0:16.0)) {
        HudNotice(p,"Заражённые рядом. Уведи их от точки или зачисти подход.");
        return false;
    }
    if(!BeginPlayer(p)) return false;
    new q[240];format(q,sizeof q,"UPDATE field_jobs SET step=step+1 WHERE id=%d AND cycle=%d AND step=%d AND cooldown=0 AND due>%d;",job,cycle,progress,gettime());
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !FieldDiscover(p,slot) || !CommitPlayer(p,"field_job_visit")) return Rollback();
    if(job==5) FieldRescueRefresh();
    return true;
}
stock bool:FieldAidStage(helper,target) {
    if(GetPlayerVirtualWorld(target)!=0 || GetPlayerInterior(target)!=0 || IsCampProtected(target) || PlayerCamp(helper)>=0) return true;
    new q[190];format(q,sizeof q,"UPDATE field_jobs SET step=1 WHERE id=5 AND step=0 AND cooldown=0 AND due>%d;",gettime());
    return SQL(q);
}
stock bool:FieldJobFinish(p,job,expected,bool:place=true) {
    new cycle,camp,site,progress,needed,due,cooldown,now=gettime();
    if(!FieldJobRead(job,cycle,camp,site,progress,needed,due,cooldown) || expected!=cycle || cooldown ||
       due<=now || (job!=3 && progress!=needed) || (place && PlayerCamp(p)!=camp && (job!=3 || CampGateNear(p)!=camp)) || DownUntil[p] || !BeginPlayer(p)) return false;
    if(job==3 && (!Spend(p,7,2) || !Spend(p,4,1) || !CampRepairStage(camp))) return Rollback();
    new q[260];format(q,sizeof q,"UPDATE field_jobs SET step=needed,cooldown=%d WHERE id=%d AND cycle=%d AND cooldown=0 AND due>%d;",now+420,job,cycle,now);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    format(q,sizeof q,"INSERT INTO field_job_completions VALUES(%d,%d,%d,%d);",job,cycle,Account[p],now);
    if(!SQL(q) || !LivingAddStock(camp,0,needed+1) || !LivingAddStock(camp,1,needed+1) ||
       !LivingAddStock(camp,job==0 || job==5?2:7,1) || !StageXP(p,0,12) || !CommitPlayer(p,"field_job_complete")) return Rollback();
    AcceptXP(p,0,12);
    if(job==3) LoadCampSecurity();
    return true;
}
stock FieldDiscoverNearby(p) {
    if(GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0) return 1;
    new bool:used[sizeof WorldLocation],site=RoadCacheNearest(PX[p],PY[p],used,35.0);
    if(site>=0 && FieldDiscoveryNear[p]!=site+1) {
        if(!FieldDiscover(p,site)) return 0;
        FieldDiscoveryNear[p]=site+1;
    }
    return 1;
}
