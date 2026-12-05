#define LW_RAIDS 4
#define LW_RAID_WORLD 600
#define LW_ROOM_OBJECTS 68
new const Float:LWRaidEntry[4][4]={
    {
        1160.0,-1340.0,13.6,90.0
    }
    ,{
        1350.0,-1640.0,13.5,90.0
    }
    ,{
        -1680.0,80.0,3.5,180.0
    }
    ,{
        315.0,2490.0,16.5,180.0
    }
}
;
new const LWRaidNames[4][]={
    "Больничное отделение","Городской супермаркет","Склад в доках","Военный бункер"
}
;
new Float:LWRaidArrival[MAX_PLAYERS][3];
new LWRaidObjects[MAX_PLAYERS][LW_ROOM_OBJECTS],LWRaidObjectCount[MAX_PLAYERS],LWRaidDoor[MAX_PLAYERS];
stock RaidHide(p) {
    NightHideRoom(p);
    for(new i;i<LWRaidObjectCount[p];i++)if(IsValidPlayerObject(p,LWRaidObjects[p][i]))DestroyPlayerObject(p,LWRaidObjects[p][i]);
    LWRaidObjectCount[p]=0;
    LWRaidDoor[p]=INVALID_OBJECT_ID;
    LWRaidSearch[p]=-1;
}
stock RaidRoomObject(p,model,Float:x,Float:y,Float:z,Float:rx=0.0,Float:ry=0.0,Float:rz=0.0) {
    if(LWRaidObjectCount[p]>=LW_ROOM_OBJECTS)return INVALID_OBJECT_ID;
    new object=CreatePlayerObject(p,model,x,y,z,rx,ry,rz,160.0);
    LWRaidObjects[p][LWRaidObjectCount[p]++]=object;
    return object;
}
stock RaidCurrent(p) {
    return World[p]>=LW_RAID_WORLD&&World[p]<LW_RAID_WORLD+4?World[p]-LW_RAID_WORLD:-1;
}
stock RaidBoxPos(box,&Float:x,&Float:y,&Float:z) {
    x=box%2?1010.0:990.0;
    y=box<2?1005.0:1016.0;
    z=300.9;
}
stock bool:RaidServiceLanding(site,&Float:x,&Float:y,&Float:z) {
    if(site<2 || site>=LW_RAIDS) return false;
    for(new i;i<8;i++) {
        new Float:angle=float(i*45);
        x=LWRaidEntry[site][0]+floatsin(angle,degrees)*34.0;
        y=LWRaidEntry[site][1]+floatcos(angle,degrees)*34.0;
        if(TerrainWalkable(x,y,z) && floatabs(z-LWRaidEntry[site][2])<4.0 && CampPerimeter(x,y,12.0)<0) {
            z+=0.9;
            return true;
        }
    }
    return false;
}
stock RaidTint(p,object,tint) {
    if(IsValidPlayerObject(p,object)) SetPlayerObjectMaterial(p,object,0,-1,"none","none",tint);
}
stock RaidRoomFurnish(p,site) {
    new const props[4][5]={{1799,2084,2146,2022,1215},{1767,1771,1742,2453,1215},
        {937,964,2040,3577,1215},{1771,2040,929,2060,1215}};
    new const tint[]={0xFFDCE7D9,0xFFE0CFB7,0xFFB3C5CE,0xFFA9AA98};
    new const rail[]={0xFF7A958C,0xFF9B7E60,0xFF556C78,0xFF62675B};
    for(new side=-1;side<=1;side+=2) for(new i;i<4;i++) {
        new Float:x=1000.0+float(side)*(site==2?13.5:13.0);
        new Float:y=1002.2+float(i)*4.2;
        new object=RaidRoomObject(p,props[site][(i+(side+1)/2)%5],x,y,300.05,0.0,0.0,side>0?270.0:90.0);
        RaidTint(p,object,tint[site]);
    }
    // Raised roof and lighting rails leave the guarded centre, doors and loot
    // aisles clear. Each room keeps a distinct distribution of overhead light.
    for(new row;row<2;row++) for(new col;col<3;col++) {
        new Float:x=990.0+float(col)*10.0,Float:y=1002.5+float(row)*10.0;
        new ceiling=RaidRoomObject(p,19379,x,y,305.1+(site==2?0.45:0.0),0.0,90.0);
        RaidTint(p,ceiling,rail[site]);
    }
    for(new i;i<3;i++) {
        new Float:x=i%2?1007.0:992.5,Float:y=1003.0+float(i)*6.8;
        if(i==2)x=999.4;
        new fixture=RaidRoomObject(p,3785,x,y,304.1,0.0,0.0,site==2?90.0:0.0);
        RaidTint(p,fixture,tint[site]);
    }
    new mark=RaidRoomObject(p,19482,999.3,1019.93,302.44,0.0,0.0,180.0);
    if(IsValidPlayerObject(p,mark)) {
        new const labels[][]={"WARD / EXIT","STOCK / EXIT","CARGO / EXIT","SHELTER / EXIT"};
        SetPlayerObjectMaterialText(p,mark,labels[site],0,OBJECT_MATERIAL_SIZE_256x128,"Arial",24,true,0xFFE4E1CF,0xFF2A382E,OBJECT_MATERIAL_TEXT_ALIGN_CENTER);
    }
}
stock RaidShow(p) {
    RaidHide(p);
    new site=RaidCurrent(p);
    if(site<0)return 0;
    new const floors[]={0xFFADBBB1,0xFFC3B49C,0xFF778891,0xFF77796C};
    for(new ix;ix<3;ix++)for(new iy;iy<3;iy++) {
        new floor=RaidRoomObject(p,19379,990.0+float(ix)*10.0,995.0+float(iy)*10.0,299.9,0.0,90.0);
        RaidTint(p,floor,floors[site]);
    }
    for(new i;i<3;i++){
        RaidRoomObject(p,19450,984.8,995.0+float(i)*10.0,301.5);
        RaidRoomObject(p,19450,1015.2,995.0+float(i)*10.0,301.5);
        RaidRoomObject(p,19450,990.0+float(i)*10.0,1020.2,301.5,0.0,0.0,90.0);
        RaidRoomObject(p,19450,990.0+float(i)*10.0,989.8,301.5,0.0,0.0,90.0);
    }
    RaidRoomObject(p,19450,992.0,996.0,301.5,0.0,0.0,90.0);
    RaidRoomObject(p,19450,1008.0,996.0,301.5,0.0,0.0,90.0);
    new q[160];
    format(q,sizeof q,"SELECT locked FROM lws_raids WHERE id=%d;",site);
    if(Scalar(q))LWRaidDoor[p]=RaidRoomObject(p,1491,999.2,996.0,300.0,0.0,0.0,0.0);
    for(new b;b<4;b++){
        new Float:x,Float:y,Float:z;
        RaidBoxPos(b,x,y,z);
        RaidRoomObject(p,site==0?2146:site==1?1981:964,x,y,z-0.6);
        RaidRoomObject(p,1271,x+1.2,y,z-0.5);
    }
    LWRaidArrival[p][0]=PX[p];
    LWRaidArrival[p][1]=PY[p];
    LWRaidArrival[p][2]=PZ[p];
    TogglePlayerControllable(p,false);
    SetTimerEx("RaidThaw",1000,false,"ii",p,Generation[p]);
    RaidRoomObject(p,929,1012.0,999.0,300.3);
    RaidRoomObject(p,1432,988.0,999.0,300.0);
    RaidRoomObject(p,1294,1000.0,1010.0,301.0);
    new Float:x,Float:y,Float:z;
    if(RaidServiceLanding(site,x,y,z)) RaidRoomObject(p,1491,999.2,1020.0,300.0);
    RaidRoomFurnish(p,site);
    NightShowRoom(p);
    return 1;
}
stock bool:RaidPrepareLogin(p) {
    LWRaidSite[p]=-1;
    LWRaidSearch[p]=-1;
    LWRaidDoor[p]=INVALID_OBJECT_ID;
    new q[350];
    format(q,sizeof q,"SELECT m.site,m.cycle,m.x,m.y,m.z,m.angle,r.remaining,r.cycle AS raid_cycle FROM lws_raid_members m JOIN lws_raids r ON r.id=m.site WHERE account_id=%d;",Account[p]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r)return false;
    if(!DB_GetRowCount(r)){
        DB_FreeResultSet(r);
        if(RaidCurrent(p)<0)return true;
        AssignRandomCamp(p);
        return SavePlayer(p);
    }
    new site=DB_GetFieldInt(r,0),cycle=DB_GetFieldInt(r,1);
    new bool:valid=DB_GetFieldInt(r,6)>0&&cycle==DB_GetFieldInt(r,7)&&World[p]==LW_RAID_WORLD+site;
    if(valid){
        // Recover positions outside the room after an interrupted load or a fall.
        if(PX[p]<985.0||PX[p]>1015.0||PY[p]<990.0||PY[p]>1020.0||PZ[p]<299.8||PZ[p]>304.0){
            PX[p]=1000.0;
            PY[p]=992.0;
            PZ[p]=300.9;
            PA[p]=0.0;
        }
        LWRaidSite[p]=site;
        LWRaidCycle[p]=cycle;
        DB_FreeResultSet(r);
        return true;
    }
    new Float:x=DB_GetFieldFloat(r,2),Float:y=DB_GetFieldFloat(r,3),Float:z=DB_GetFieldFloat(r,4),Float:a=DB_GetFieldFloat(r,5);
    DB_FreeResultSet(r);
    if(!BeginPlayer(p))return false;
    format(q,sizeof q,"DELETE FROM lws_raid_members WHERE account_id=%d;",Account[p]);
    if(!SQL(q))return Rollback();
    format(q,sizeof q,"UPDATE characters SET x=%.5f,y=%.5f,z=%.5f,angle=%.4f,interior=0,world=0 WHERE account_id=%d;",x,y,z,a,Account[p]);
    if(!SQL(q)||!CommitPlayer(p,"raid_recovery"))return Rollback();
    PX[p]=x;
    PY[p]=y;
    PZ[p]=z;
    PA[p]=a;
    Inside[p]=0;
    World[p]=0;
    return true;
}
stock bool:RaidEnter(p,site,bool:place=true,bool:service=false) {
    if(site<0 || site>=LW_RAIDS || DownUntil[p] || RaidCurrent(p)>=0) return false;
    new Float:x=LWRaidEntry[site][0],Float:y=LWRaidEntry[site][1],Float:z=LWRaidEntry[site][2];
    if(service && !RaidServiceLanding(site,x,y,z)) return false;
    if((place && (GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0 || GetPlayerState(p)!=PLAYER_STATE_ONFOOT ||
        !IsPlayerInRangeOfPoint(p,5.0,x,y,z))) || !BeginPlayer(p)) return false;
    new q[450];
    format(q,sizeof q,"SELECT count(*) FROM lws_raid_members WHERE account_id=%d;",Account[p]);
    if(Scalar(q)>0)return Rollback();
    format(q,sizeof q,"SELECT remaining,cooldown,cycle FROM lws_raids WHERE id=%d;",site);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r)return Rollback();
    new remaining=DB_GetFieldInt(r,0),cooldown=DB_GetFieldInt(r,1),cycle=DB_GetFieldInt(r,2);
    DB_FreeResultSet(r);
    if(!remaining){
        if(cooldown>0)return Rollback();
        cycle++;
        format(q,sizeof q,"UPDATE lws_raids SET cycle=%d,remaining=900,locked=1 WHERE id=%d AND remaining=0 AND cooldown=0;",cycle,site);
        if(!SQL(q)||Scalar("SELECT changes();")!=1)return Rollback();
        for(new b;b<4;b++){
            format(q,sizeof q,"INSERT INTO lws_raid_boxes VALUES(%d,%d,%d,NULL);",site,cycle,b);
            if(!SQL(q))return Rollback();
        }
        for(new g;g<4+site;g++){
            format(q,sizeof q,"INSERT INTO lws_raid_guards VALUES(%d,%d,%d,%.2f);",site,cycle,g,InfectedHP(g%4));
            if(!SQL(q))return Rollback();
        }
    }
    format(q,sizeof q,"INSERT INTO lws_raid_members VALUES(%d,%d,%d,%.5f,%.5f,%.5f,%.4f);",Account[p],site,cycle,PX[p],PY[p],PZ[p],PA[p]);
    if(!SQL(q))return Rollback();
    new Float:arrivalY=service ? 1018.5:992.0;
    format(q,sizeof q,"UPDATE characters SET x=1000,y=%.1f,z=300.9,angle=0,interior=0,world=%d WHERE account_id=%d;",arrivalY,LW_RAID_WORLD+site,Account[p]);
    if(!SQL(q)||!CommitPlayer(p,"raid_enter"))return Rollback();
    PX[p]=1000.0;
    PY[p]=arrivalY;
    PZ[p]=300.9;
    PA[p]=0.0;
    Inside[p]=0;
    World[p]=LW_RAID_WORLD+site;
    LWRaidSite[p]=site;
    LWRaidCycle[p]=cycle;
    if(Spawned[p]){
        RaidShow(p);
        SetPlayerVirtualWorld(p,World[p]);
        SetPlayerInterior(p,0);
        SetPlayerPos(p,PX[p],PY[p],PZ[p]);
        SetPlayerFacingAngle(p,0.0);
    }
    return true;
}
stock bool:RaidExit(p,bool:force=false,bool:service=false) {
    new site=RaidCurrent(p),Float:sx,Float:sy,Float:sz;
    if(site<0 || (!force && (DownUntil[p] || !IsPlayerInRangeOfPoint(p,4.0,1000.0,service ? 1018.5:992.0,300.9))) ||
       (service && !RaidServiceLanding(site,sx,sy,sz)) || !BeginPlayer(p)) return false;
    new q[300];
    format(q,sizeof q,"SELECT x,y,z,angle FROM lws_raid_members WHERE account_id=%d;",Account[p]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r)return Rollback();
    if(!DB_GetRowCount(r)){
        DB_FreeResultSet(r);
        return Rollback();
    }
    new Float:x=DB_GetFieldFloat(r,0),Float:y=DB_GetFieldFloat(r,1),Float:z=DB_GetFieldFloat(r,2),Float:a=DB_GetFieldFloat(r,3);
    DB_FreeResultSet(r);
    if(service) {x=sx;y=sy;z=sz;a=0.0;}
    format(q,sizeof q,"UPDATE characters SET x=%.5f,y=%.5f,z=%.5f,angle=%.4f,interior=0,world=0 WHERE account_id=%d;",x,y,z,a,Account[p]);
    if(!SQL(q))return Rollback();
    format(q,sizeof q,"DELETE FROM lws_raid_members WHERE account_id=%d;",Account[p]);
    if(!SQL(q))return Rollback();
    format(q,sizeof q,"SELECT count(*) FROM lws_raid_members WHERE site=%d AND cycle=%d;",site,LWRaidCycle[p]);
    if(Scalar(q)==0){
        format(q,sizeof q,"SELECT count(*) FROM lws_raid_boxes WHERE site=%d AND cycle=%d AND claimed_by IS NULL;",site,LWRaidCycle[p]);
        if(Scalar(q)==0){
            format(q,sizeof q,"UPDATE lws_raids SET remaining=0,cooldown=600 WHERE id=%d;",site);
            if(!SQL(q))return Rollback();
        }
    }
    if(!CommitPlayer(p,"raid_exit"))return Rollback();
    PX[p]=x;
    PY[p]=y;
    PZ[p]=z;
    PA[p]=a;
    Inside[p]=0;
    World[p]=0;
    LWRaidSite[p]=-1;
    RaidHide(p);
    if(Spawned[p]){
        SetPlayerVirtualWorld(p,0);
        SetPlayerInterior(p,0);
        SetPlayerPos(p,x,y,z);
        SetPlayerFacingAngle(p,a);
        TogglePlayerControllable(p,DownUntil[p]==0);
    }
    return true;
}
stock bool:RaidUnlock(p,bool:place=true) {
    new site=RaidCurrent(p);
    if(site<0||DownUntil[p]||(place&&!IsPlayerInRangeOfPoint(p,3.5,1000.0,996.0,300.9))||!BeginPlayer(p))return false;
    new q[250];
    format(q,sizeof q,"UPDATE lws_raids SET locked=0 WHERE id=%d AND cycle=%d AND locked=1 AND remaining>0;",site,LWRaidCycle[p]);
    if(!SQL(q)||Scalar("SELECT changes();")!=1)return Rollback();
    format(q,sizeof q,"UPDATE lockpick_tools SET qty=qty-1 WHERE account_id=%d AND qty>0;",Account[p]);
    if(!SQL(q)||Scalar("SELECT changes();")!=1||!CommitPlayer(p,"raid_unlock"))return Rollback();
    for(new peer;peer<MAX_PLAYERS;peer++)if(Auth[peer]&&RaidCurrent(peer)==site&&IsValidPlayerObject(peer,LWRaidDoor[peer])){
        DestroyPlayerObject(peer,LWRaidDoor[peer]);
        LWRaidDoor[peer]=INVALID_OBJECT_ID;
    }
    return true;
}
stock bool:RaidLoot(p,box,bool:place=true) {
    new site=RaidCurrent(p);
    new Float:x,Float:y,Float:z;
    RaidBoxPos(box,x,y,z);
    if(site<0||box<0||box>3||DownUntil[p]||(place&&!IsPlayerInRangeOfPoint(p,2.5,x,y,z))||!BeginPlayer(p))return false;
    new q[450];
    format(q,sizeof q,"SELECT count(*) FROM lws_raids WHERE id=%d AND cycle=%d AND remaining>0 AND locked=0;",site,LWRaidCycle[p]);
    if(Scalar(q)!=1)return Rollback();
    format(q,sizeof q,"UPDATE lws_raid_boxes SET claimed_by=%d WHERE site=%d AND cycle=%d AND box=%d AND claimed_by IS NULL;",Account[p],site,LWRaidCycle[p],box);
    if(!SQL(q)||Scalar("SELECT changes();")!=1)return Rollback();
    new item=site==0?(box%2?10:2):site==1?(box%2?1:0):site==2?(box%2?7:6):(box%2?3:7);
    if(!Grant(p,item,site==3?1:2)||!StageXP(p,0,15))return Rollback();
    format(q,sizeof q,"SELECT count(*) FROM lws_raid_boxes WHERE site=%d AND cycle=%d AND claimed_by IS NULL;",site,LWRaidCycle[p]);
    if(Scalar(q)==0){
        new source[80];
        format(source,sizeof source,"raid:%d:%d",site,LWRaidCycle[p]);
        if(!LivingEvent(2,source,Account[p]))return Rollback();
    }
    if(!CommitPlayer(p,"raid_supplies"))return Rollback();
    AcceptXP(p,0,15);
    return true;
}
stock bool:RaidStartSearch(p,box) {
    if(box<0||box>3||RaidCurrent(p)<0||DownUntil[p]||LWRaidSearch[p]>=0)return false;
    new Float:x,Float:y,Float:z;
    RaidBoxPos(box,x,y,z);
    if(!IsPlayerInRangeOfPoint(p,2.5,x,y,z))return false;
    LWRaidSearch[p]=box;
    LWRaidSearchAt[p]=gettime()+5-LivingRank(p,2);
    LWRaidSearchGeneration[p]=Generation[p];
    HudNotice(p,"Идёт обыск. Оставайся рядом");
    return true;
}
stock RaidSearchTick(p) {
    if(LWRaidSearch[p]<0)return 0;
    new Float:x,Float:y,Float:z;
    RaidBoxPos(LWRaidSearch[p],x,y,z);
    if(DownUntil[p]||Generation[p]!=LWRaidSearchGeneration[p]||RaidCurrent(p)<0||!IsPlayerInRangeOfPoint(p,2.5,x,y,z)){
        LWRaidSearch[p]=-1;
        return 0;
    }
    if(gettime()>=LWRaidSearchAt[p]){
        new box=LWRaidSearch[p];
        LWRaidSearch[p]=-1;
        Message(p,RaidLoot(p,box));
    }
    return 1;
}
stock RaidGuardSave(slot) {
    if(ZDomain[slot]!=2||!NPC_IsValid(Zombie[slot]))return 0;
    new q[250];
    format(q,sizeof q,"UPDATE lws_raid_guards SET hp=%.2f WHERE site=%d AND cycle=(SELECT cycle FROM lws_raids WHERE id=%d) AND slot=%d AND hp>0;",NPC_IsDead(Zombie[slot])?0.0:NPC_GetHealth(Zombie[slot]),ZGroup[slot],ZGroup[slot],ZLocal[slot]);
    return SQL(q);
}
stock RaidNPCStep(slot) {
    new n=Zombie[slot],site=ZGroup[slot];
    if(!NPC_IsValid(n)) return 0;
    new target=INVALID_PLAYER_ID,bool:occupied;
    new Float:best=1000.0,Float:x,Float:y,Float:z,Float:angle;
    NPC_GetPos(n,x,y,z);
    NPC_GetFacingAngle(n,angle);
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && !DownUntil[p] &&
        RaidCurrent(p)==site && GetPlayerVirtualWorld(p)==LW_RAID_WORLD+site) {
        occupied=true;
        new Float:a,Float:b,Float:c;
        GetPlayerPos(p,a,b,c);
        new Float:d=(x-a)*(x-a)+(y-b)*(y-b)+(z-c)*(z-c);
        new Float:range=GetPlayerSpecialAction(p)==SPECIAL_ACTION_DUCK ? 8.0:23.0;
        if(d<best && InfectedCone(angle,a-x,b-y,range) && floatabs(z-c)<3.0) {
            best=d;target=p;
        }
    }
    if(!occupied || NPC_IsDead(n)) {
        RaidGuardSave(slot);NPC_Destroy(n);Zombie[slot]=INVALID_PLAYER_ID;
        return 0;
    }
    if(x<985.0 || x>1015.0 || y<990.5 || y>1020.0 || floatabs(z-300.9)>4.0) {
        NPC_SetPos(n,1000.0,1005.0,300.9);NPC_StopMove(n);
        return 1;
    }
    if(floatabs(z-300.9)>0.22) NPC_SetPos(n,x,y,300.9);
    if(!InfectedCanAct(slot)) return 1;
    if(target!=INVALID_PLAYER_ID) {
        GetPlayerPos(target,ZTrail[slot][0],ZTrail[slot][1],ZTrail[slot][2]);
        ZMemoryUntil[slot]=gettime()+5;
    }
    if(target!=INVALID_PLAYER_ID && best<2.9) {
        StartInfectedSwing(slot,target);
    }
    else if(ZMemoryUntil[slot]>gettime()) {
        new Float:tx=ZTrail[slot][0],Float:ty=ZTrail[slot][1];
        if(tx>=985.0 && tx<=1015.0 && ty>=990.5 && ty<=1020.0) NPC_Move(n,tx,ty,300.9,NPC_MOVE_TYPE_WALK,NPC_MOVE_SPEED_AUTO,0.8);
    }
    else if(ZWanderAt[slot]<=gettime()) {
        ZWanderAt[slot]=gettime()+5+random(6);
        NPC_SetFacingAngle(n,float(random(360)));
    }
    return 1;
}
stock RaidSpawnGuards(site) {
    new bool:occupied;
    for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p]&&RaidCurrent(p)==site){
        occupied=true;
        break;
    }
    if(!occupied)return 0;
    new q[350];
    format(q,sizeof q,"SELECT g.slot,g.hp FROM lws_raid_guards g JOIN lws_raids r ON r.id=g.site AND r.cycle=g.cycle WHERE g.site=%d AND g.hp>0 AND r.remaining>0 AND (r.locked=0 OR %d);",site,_:NightDockGuards(site));
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r)return 0;
    for(new row,n=DB_GetRowCount(r);row<n;row++){
        new guard=DB_GetFieldInt(r,0);
        new bool:exists;
        for(new s;s<ZCOUNT;s++)if(ZDomain[s]==2&&ZGroup[s]==site&&ZLocal[s]==guard&&NPC_IsValid(Zombie[s])){
            exists=true;
            break;
        }
        if(!exists && !LivingNPCBudget())break;
        if(!exists)for(new s;s<ZCOUNT;s++)if(!NPC_IsValid(Zombie[s])){
            new name[24];
            format(name,sizeof name,"ZS_Raid_%d_%d",site,guard);
            new npc=NPC_Create(name);
            if(NPC_IsValid(npc)){
                Zombie[s]=npc;
                ZDomain[s]=2;
                ZGroup[s]=site;
                ZLocal[s]=guard;
                ZKind[s]=guard%4;
                ZCreated[s]=gettime();
                ZCredited[s]=false;
                ResetInfectedSenses(s);
                NPC_Spawn(npc);
                NPC_SetVirtualWorld(npc,LW_RAID_WORLD+site);
                NPC_SetSkin(npc,InfectedSkin(ZKind[s],RegionAt(LWRaidEntry[site][0],LWRaidEntry[site][1]),guard));
                NPC_SetPos(npc,990.0+float(guard%4)*6.0,1003.0+float(guard/4)*10.0,300.9);
                NPC_SetHealth(npc,DB_GetFieldFloat(r,1));
            }
            break;
        }
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    return 1;
}
stock RaidTick(seconds) {
    new q[250];
    for(new site;site<4;site++){
        new bool:occupied;
        for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p]&&RaidCurrent(p)==site){
            occupied=true;
            break;
        }
        if(occupied){
            format(q,sizeof q,"UPDATE lws_raids SET remaining=MAX(0,remaining-%d),cooldown=CASE WHEN remaining<=%d THEN 600 ELSE cooldown END WHERE id=%d AND remaining>0;",seconds,seconds,site);
            SQL(q);
            RaidSpawnGuards(site);
        }
        else if(LivingHumans()){
            format(q,sizeof q,"UPDATE lws_raids SET cooldown=MAX(0,cooldown-%d) WHERE id=%d AND remaining=0;",seconds,site);
            SQL(q);
        }
        format(q,sizeof q,"SELECT remaining FROM lws_raids WHERE id=%d;",site);
        if(!Scalar(q))for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p]&&RaidCurrent(p)==site)RaidExit(p,true);
    }
    for(new s;s<ZCOUNT;s++)if(ZDomain[s]==2&&NPC_IsValid(Zombie[s]))RaidGuardSave(s);
}
stock RaidInteract(p,&target) {
    if(RaidCurrent(p)<0)return 0;
    if(IsPlayerInRangeOfPoint(p,3.0,1000.0,992.0,300.9)){
        target=5;
        return 1;
    }
    if(IsPlayerInRangeOfPoint(p,3.0,1000.0,1018.5,300.9)) {
        new Float:x,Float:y,Float:z;
        if(RaidServiceLanding(RaidCurrent(p),x,y,z)) {target=6;return 1;}
    }
    if(IsPlayerInRangeOfPoint(p,3.0,1000.0,996.0,300.9)){
        new q[128];
        format(q,sizeof q,"SELECT locked FROM lws_raids WHERE id=%d;",RaidCurrent(p));
        if(Scalar(q)==1) {target=0;return 1;}
    }
    for(new b;b<4;b++){
        new Float:x,Float:y,Float:z;
        RaidBoxPos(b,x,y,z);
        if(IsPlayerInRangeOfPoint(p,2.5,x,y,z)){
            target=b+1;
            return 1;
        }
    }
    return 0;
}
forward RaidThaw(p,generation);
public RaidThaw(p,generation) {
    if(Auth[p]&&Spawned[p]&&Generation[p]==generation&&RaidCurrent(p)>=0){
        SetPlayerPos(p,LWRaidArrival[p][0],LWRaidArrival[p][1],LWRaidArrival[p][2]);
        TogglePlayerControllable(p,DownUntil[p]==0);
    }
    return 1;
}
