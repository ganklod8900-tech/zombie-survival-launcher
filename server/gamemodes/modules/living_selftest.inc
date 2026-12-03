stock LivingTestSeed(p,item,qty) {
    new q[200];
    format(q,sizeof q,"INSERT OR REPLACE INTO inventory VALUES(%d,%d,%d);",Account[p],item,qty);
    return SQL(q);
}
stock LivingTestClearBag(p) {
    new q[150];
    format(q,sizeof q,"DELETE FROM inventory WHERE account_id=%d;",Account[p]);
    return SQL(q);
}
stock NightTransportTest(p,peer) {
    NPC_SetPos(p,CampPos[0][0],CampPos[0][1],CampPos[0][2]);
    Test(TerminalShow(p,NIGHT_PAGE) && TerminalChoose(p,1) && NightPhase==NIGHT_DOCKED &&
        !NightStart(peer,false),"only one night convoy can start from the native camp menu");
    TerminalClose(p);
    new Float:fx,Float:fy,Float:fz,Float:sx,Float:sy,Float:sz,target;
    NightPoint(NIGHT_FRONT,fx,fy,fz);
    Test(NightPoint(NIGHT_SIDE,sx,sy,sz) && (sx-fx)*(sx-fx)+(sy-fy)*(sy-fy)>900.0,
        "dock service approach has a distinct walkable entrance");
    NPC_SetPos(p,sx,sy,sz);
    Test(NightAlt(p,target) && target==NIGHT_SIDE && RaidEnter(p,NIGHT_DOCK,false,true) &&
        PY[p]==1018.5 && NightRoomShown[p],"service route loads the back of the raid with a physical crate");
    NPC_SetPos(peer,fx,fy,fz);
    Test(NightAlt(peer,target) && target==NIGHT_FRONT && RaidEnter(peer,NIGHT_DOCK,false) &&
        PY[peer]==992.0,"main route enters the loading hall ahead of the locked partition");
    NPC_SetPos(p,1000.0,1012.0,300.9);
    NPC_SetPos(peer,1000.0,1012.0,300.9);
    new crew[8],name[24],bool:crewReady=true,scenes;
    new const sceneSites[]={2,48,57,60,65};
    for(new i;i<sizeof crew;i++) {
        format(name,sizeof name,"ZS_ConvoyCrew_%d",i);
        crew[i]=NPC_Create(name);
        if(!NPC_IsValid(crew[i])) {crewReady=false;continue;}
        NPC_Spawn(crew[i]);
        format(name,sizeof name,"__convoy_%d",i);
        TestCharacter(crew[i],name);Spawned[crew[i]]=true;
        new site=sceneSites[i%sizeof sceneSites];
        NPC_SetPos(crew[i],WorldLocation[site][0],WorldLocation[site][1],13.5);
        if(TickWasteland(crew[i],true) && WasteCount[crew[i]]>0 && WasteCount[crew[i]]<=WASTE_OBJECTS) scenes++;
        if(!RaidEnter(crew[i],NIGHT_DOCK,false,true)) crewReady=false;
        NPC_SetPos(crew[i],1000.0,1012.0,300.9);
    }
    Test(scenes==sizeof crew,"simultaneous clients in five regions receive independently bounded scenery");
    Test(crewReady && NightAlt(p,target) && target==NIGHT_PICKUP && InteractionOpen(p) &&
        TerminalChoose(p,0) && NightPhase==NIGHT_HAND && !NightRoomShown[p],"native Alt action picks up the crate for a ten-account crew");
    new duplicates=_:NightTake(peer,false);
    for(new i;i<sizeof crew;i++) if(NPC_IsValid(crew[i])) {
        if(NightTake(crew[i],false)) duplicates++;
        RaidExit(crew[i],true,true);
        Auth[crew[i]]=false;Spawned[crew[i]]=false;NPC_Destroy(crew[i]);
    }
    Test(!duplicates,"nine competing accounts cannot claim the same marked crate");
    Test(RaidExit(p,true,true) && RaidExit(peer,true),"crew leaves the storehouse through both exits");
    new v=CarByID(1),q[255];
    Test(v!=INVALID_VEHICLE_ID,"convoy has an ordinary persistent car for transport");
    if(v==INVALID_VEHICLE_ID) return 0;
    VLocked[v]=false;
    format(q,sizeof q,"INSERT INTO vehicle_cargo(vehicle_id,item,qty) VALUES(%d,0,%d);",VehicleID[v],VehicleCapacity(v)-NIGHT_SPACE+1);
    Test(SQL(q) && !NightMoveTrunk(p,v,true,false),"a full trunk rejects the reserved crate volume");
    format(q,sizeof q,"UPDATE vehicle_cargo SET qty=qty-1 WHERE vehicle_id=%d AND item=0;",VehicleID[v]);
    Test(SQL(q) && LivingTestSeed(p,0,1) && NightMoveTrunk(p,v,true,false) && NightTrunkSpace(v)==NIGHT_SPACE &&
        !Transfer(p,true,v,0,1,false) && ItemQty(p,0)==1,"crate fills the reserved volume and prevents inventory overfill");
    Test(!NightMoveTrunk(p,v,true,false),"stale loading cannot add a second crate");
    return 1;
}
stock NightResumeTest(p) {
    new v=CarByID(1);
    Test(v!=INVALID_VEHICLE_ID && NightPhase==NIGHT_TRUNK && NightTrunkSpace(v)==NIGHT_SPACE,
        "convoy crate remains in the same persistent trunk on restart");
    if(v==INVALID_VEHICLE_ID) return 0;
    VDead[v]=true;VHealth[v]=0.0;
    Test(SaveVehicle(v) && NightPhase==NIGHT_GROUND && IsValidObject(NightObject) &&
        !NightTrunkSpace(v),"wreck drops one physical crate in the same transaction");
    DestroyVehicle(v);VehicleID[v]=0;
    Test(NightTake(p,false) && !NightTake(p,false),"salvage from the wreck is exclusive");
    v=CarByID(2);
    Test(v!=INVALID_VEHICLE_ID,"replacement car is available");
    if(v==INVALID_VEHICLE_ID) return 0;
    VLocked[v]=false;
    Test(NightMoveTrunk(p,v,true,false) && NightMoveTrunk(p,v,false,false),
        "crate can transfer to and from a replacement car");
    Test(!NightDeliver(p,true),"delivery checks the real destination");
    new parts=LivingStock(NIGHT_CAMP,7),fuel=LivingStock(NIGHT_CAMP,4);
    Test(SQL("UPDATE camp_security SET integrity=0,lit=0 WHERE camp=1;") && LoadCampSecurity() &&
        NightDeliver(p,false) && !NightDeliver(p,false) && CampLit[NIGHT_CAMP] && CampIntegrity[NIGHT_CAMP]==100 &&
        LivingStock(NIGHT_CAMP,7)==parts+8 && LivingStock(NIGHT_CAMP,4)==fuel+4 && !NightStart(p,false),
        "delivery restores camp power and deposits supplies once before cooldown");
    Test(SQL("UPDATE night_convoy SET until_at=0;") && NightRead() && NightStart(p,false) && NightTake(p,false),
        "a later cycle can leave a crate in somebody's hands");
    NightPoint(NIGHT_SIDE,PX[p],PY[p],PZ[p]);
    Test(SavePlayer(p),"held crate records its last outdoor position");
    return 1;
}
stock NightRecoverTest() {
    new Float:x,Float:y,Float:z,Float:ground;
    Test(NightPhase==NIGHT_GROUND && NightCarrier==0 && NightVehicle==0 && IsValidObject(NightObject) &&
        NightPoint(NIGHT_PICKUP,x,y,z) && TerrainWalkable(x,y,ground) && floatabs(z-ground-0.9)<0.2,
        "boot recovers a held crate as a physical box on walkable ground");
    Test(Scalar("SELECT count(*) FROM events WHERE action='night_convoy_delivery';")==1,
        "recovery never duplicates the previous delivery reward");
    printf("NIGHT RECOVERY COMPLETE healthy=%d",_:Healthy);
}
stock LivingTest() {
    new p=NPC_Create("ZS_LivingProbe"),peer=NPC_Create("ZS_LivingPeer"),q[600];
    Test(NPC_IsValid(p)&&NPC_IsValid(peer),"living native actors available");
    if(!NPC_IsValid(p)||!NPC_IsValid(peer))return 0;
    NPC_Spawn(p);
    NPC_Spawn(peer);
    TestCharacter(p,"__living");
    TestCharacter(peer,"__livingpeer");
    Spawned[p]=true;
    Spawned[peer]=true;
    SpawnShieldUntil[p]=0;
    SpawnShieldUntil[peer]=0;
    NPC_SetPos(p,2480.0,-1668.0,13.4);
    NPC_SetPos(peer,2481.0,-1668.0,13.4);
    Test(LivingReady&&Scalar("SELECT version FROM lws_meta;")==1,"additive living schema is ready");
    Test(!LivingCanEdit(p)&&!EditorCommit(p,0,1271,1428.0,-1730.0,12.8,0.0,0.0,0.0,0,0,false),"ordinary account cannot edit the world");
    new revision=Revision[p];
    LivingTestSeed(p,0,10);
    LivingTestSeed(p,1,10);
    Test(LivingDonate(p,0,0,10,false)&&LivingDonate(p,0,1,10,false),"community donations debit inventory atomically");
    Test(!LivingDonate(p,0,0,1,false)&&ItemQty(p,0)==0&&LivingStock(0,0)==10,"empty donation cannot mint community supplies");
    Test(Revision[p]==revision+2&&LivingRecruit(p,0,false),"resident recruitment is durable and uses communal food");
    Test(LivingStock(0,0)==8&&LivingStock(0,1)==8,"recruitment consumes its published cost");
    new worker=Scalar("SELECT max(id) FROM lws_residents;");
    Test(!LivingAssign(p,worker,4,false),"medical tasks require the clinic upgrade");
    Test(LivingAssign(p,worker,1,false)&&!LivingAssign(peer,worker,1,false),"resident cannot start two tasks concurrently");
    new seconds=Scalar("SELECT remaining FROM lws_residents LIMIT 1;");
    LivingCampTick(5);
    Test(Scalar("SELECT remaining FROM lws_residents LIMIT 1;")==seconds,"offline camps do not advance work or rations");
    LivingCampTick(180,true);
    Test(LivingCollect(p,worker,false)&&!LivingCollect(peer,worker,false),"resident output is collected exactly once");
    Test(LivingStock(0,6)==3,"scavenger deposits the correct community output");
    LivingAddStock(0,5,30);
    LivingAddStock(0,6,30);
    LivingAddStock(0,7,20);
    Test(LivingUpgrade(p,0,false)&&!LivingUpgrade(peer,0,false),"one funded settlement project is shared by all players");
    LivingCampTick(360,true);
    Test(LWTier[0]==2&&LivingAssign(p,worker,4,false),"camp upgrade persists and unlocks medical jobs");
    LivingCampTick(180,true);
    Test(LivingCollect(p,worker,false),"upgraded medical task produces supplies");
    Test(StoryAdvance()&&LWStoryPhase==1&&StoryAdvance()&&LWStoryPhase==2,"campaign recognises rescue and settlement objectives");
    new storyClaims=Scalar("SELECT count(*) FROM lws_story_claims;");
    StoryAdvance();
    Test(Scalar("SELECT count(*) FROM lws_story_claims;")==storyClaims,"repeated journal refresh does not duplicate chapter rewards");
    for(new k;k<3;k++)XP[p][k]=500;
    Test(SavePlayer(p),"talent prerequisite XP checkpoint");
    for(new kind;kind<4;kind++)for(new rank;rank<3;rank++)Test(LivingBuyPerk(p,kind,false),"earned talent point unlocks one rank");
    Test(!LivingBuyPerk(p,0,false)&&!LivingBuyPerk(p,8,false)&&LivingRank(p,0)==3,"talent rank and index bounds are enforced");
    Test(RepairTime(p)<6000&&NeedsRate(p)<0.7,"talents affect real repair and survival formulas");
    LivingTestClearBag(p);
    LivingTestClearBag(peer);
    format(q,sizeof q,"INSERT OR REPLACE INTO lockpick_tools VALUES(%d,2);",Account[p]);
    SQL(q);
    Test(RaidEnter(p,3,false)&&World[p]==LW_RAID_WORLD+3&&LWRaidObjectCount[p]>=50 && LWRaidObjectCount[p]<LW_ROOM_OBJECTS,"military raid creates a themed player-object room within its budget");
    Test(!RaidLoot(p,0,false)&&RaidUnlock(p,false)&&!RaidUnlock(p,false),"locked raid requires exactly one lockpick");
    Test(LockpickCount(p)==1,"opening the raid door debits one lockpick only");
    Test(RaidEnter(peer,3,false)&&LWRaidCycle[p]==LWRaidCycle[peer],"team members enter the same persistent raid cycle");
    new cycle=LWRaidCycle[p],limit=ZombieLimit;
    ZombieLimit=1;
    RaidSpawnGuards(3);
    new alive;
    for(new s;s<ZCOUNT;s++)if(NPC_IsValid(Zombie[s]))alive++;
    Test(alive==1,"raid guards obey the global NPC budget");
    ZombieLimit=limit;
    RaidSpawnGuards(3);
    new guard=-1;
    for(new s;s<ZCOUNT;s++)if(ZDomain[s]==2&&NPC_IsValid(Zombie[s])){
        guard=s;
        break;
    }
    if(guard>=0){
        NPC_SetHealth(Zombie[guard],37.0);
        RaidGuardSave(guard);
        format(q,sizeof q,"SELECT CAST(hp AS INTEGER) FROM lws_raid_guards WHERE site=3 AND cycle=%d AND slot=%d;",cycle,ZLocal[guard]);
        Test(Scalar(q)==37,"remaining raid guard health is durable");
    }
    Test(RaidLoot(p,0,false)&&!RaidLoot(peer,0,false),"two players cannot claim the same container");
    for(new b=1;b<4;b++)Test(RaidLoot(b%2?p:peer,b,false),"separate raid containers reward the team");
    Test(StoryAdvance()&&LWStoryPhase==3,"completed bunker search unlocks the district chapter");
    new Float:exitX,Float:exitY,Float:exitZ;
    Test(RaidServiceLanding(3,exitX,exitY,exitZ) && !RaidExit(p,false,true),"bunker service exit needs a valid ground landing and nearby player");
    NPC_SetPos(p,1000.0,1018.5,300.9);
    Test(RaidExit(p,false,true) && World[p]==0 && PX[p]==exitX && PY[p]==exitY && PZ[p]==exitZ &&
        RaidExit(peer,true) && World[peer]==0,"bunker service exit leads to a different landing and regular exit still works");
    Test(Scalar("SELECT remaining FROM lws_raids WHERE id=3;")==0&&Scalar("SELECT cooldown FROM lws_raids WHERE id=3;")==600,"completed empty raid enters its persistent reset timer");
    Test(!RaidEnter(p,3,false),"raid cannot reset immediately for duplicate loot");
    for(new s;s<ZCOUNT;s++)if(NPC_IsValid(Zombie[s])){
        NPC_Destroy(Zombie[s]);
        Zombie[s]=INVALID_PLAYER_ID;
        ZDomain[s]=0;
    }
    for(new d;d<2;d++){
        for(new k;k<3;k++)DistrictKill(DistrictPos[d][0],DistrictPos[d][1],DistrictPos[d][2]);
        LivingTestSeed(p,7,2);
        LivingTestSeed(p,4,1);
        LivingTestSeed(p,6,2);
        Test(DistrictAction(p,d,"claim",false),"chapter uses actual district capture transactions");
    }
    Test(StoryAdvance()&&LWStoryPhase==4&&ConvoyStart(p,false)&&!ConvoyStart(peer,false),"shared convoy starts once at the proper chapter");
    new remaining=Scalar("SELECT remaining FROM lws_convoy;");
    ConvoyTick(5);
    Test(Scalar("SELECT remaining FROM lws_convoy;")==remaining,"offline convoy time does not elapse");
    Test(NPC_PutInVehicle(p,LWConvoyVehicle,0),"convoy accepts a native driver");
    for(new step;step<3;step++){
        SetVehiclePos(LWConvoyVehicle,LWConvoyRoute[step][0],LWConvoyRoute[step][1],LWConvoyRoute[step][2]);
        ConvoyTick(5,true);
    }
    Test(Scalar("SELECT active FROM lws_convoy;")==0&&Scalar("SELECT route FROM lws_convoy;")==3,"escort requires ordered checkpoints on the actual mission vehicle");
    NPC_RemoveFromVehicle(p);
    Test(StoryAdvance()&&LWStoryPhase==5,"escorted supply event advances the campaign once");
    SQL("BEGIN IMMEDIATE;");
    LivingEvent(5,"evac:test:living",Account[p]);
    SQL("COMMIT;");
    StoryAdvance();
    Test(LWStoryPhase==6&&Scalar("SELECT count(*) FROM lws_story_claims;")==6,"six campaign chapters have one durable team reward each");
    new stockBefore=LivingStock(0,0);
    StoryAdvance();
    Test(LivingStock(0,0)==stockBefore,"completed campaign cannot be farmed by reopening the journal");
    NPC_SetPos(p,1428.0,-1730.0,13.3);
    PX[p]=1428.0;
    PY[p]=-1730.0;
    PZ[p]=13.3;
    format(q,sizeof q,"INSERT INTO lws_editors VALUES(%d);",Account[p]);
    SQL(q);
    Test(EditorCommit(p,0,1271,1429.0,-1730.0,12.8,0.0,0.0,0.0,0,0,false),"host editor commits a bounded stock object");
    new object=Scalar("SELECT max(id) FROM lws_edits;");
    Test(LWEditCount==1&&IsValidObject(LWEditObjects[0][0]),"saved editor object is recreated with an actual native");
    Test(!EditorCommit(p,0,999999,1428.0,-1730.0,12.8,0.0,0.0,0.0,0,0,false),"editor palette rejects arbitrary model IDs");
    Test(EditorCommit(p,0,1271,1430.0,-1730.0,12.8,0.0,0.0,0.0,object,0,false)&&!EditorDelete(p,object,0),"editor revisions reject stale deletion after a move");
    Test(EditorCommit(p,2,3243,1410.0,-1730.0,12.4,0.0,0.0,0.0,0,0,false)&&WorldRefugeAt(1410.0,-1730.0,13.3)>=0,"custom refuge supplies a protected area");
    Test(EditorCommit(p,3,0,1450.0,-1730.0,12.4,0.0,0.0,0.0,0,0,false)&&WorldZoneAt(1450.0,-1730.0,13.3)>=0,"custom infected zone is authoritative world data");
    Test(EditorCommit(p,1,400,1420.0,-1730.0,12.4,0.0,0.0,0.0,0,0,false),"editor vehicle uses normal persistent vehicle storage");
    new editCar=Scalar("SELECT max(id) FROM lws_edits;"),stable=Scalar("SELECT max(id) FROM vehicles;");
    format(q,sizeof q,"UPDATE vehicles SET owner_id=%d WHERE id=%d;",Account[p],stable);
    SQL(q);
    Test(!EditorDelete(p,editCar,0),"world editor cannot erase a player's claimed car");
    format(q,sizeof q,"DELETE FROM lws_editors WHERE account_id=%d;",Account[p]);
    SQL(q);
    Test(!EditorDelete(p,object,1),"revoking editor rights invalidates pending actions");
    SQL("UPDATE lws_hordes SET state=1,remaining=5,target=0,kills=0,strength=6,epoch=5 WHERE id=0;");
    HordeRefresh();
    HordeTick(5,true);
    Test(LWHordeState[0]==2,"approaching horde enters a genuine siege phase");
    limit=ZombieLimit;
    ZombieLimit=2;
    HordeSpawn(0,true);
    alive=0;
    for(new s;s<ZCOUNT;s++)if(NPC_IsValid(Zombie[s]))alive++;
    Test(alive<=2&&alive>0,"migrating hordes share the same native NPC cap");
    ZombieLimit=limit;
    SQL("UPDATE lws_hordes SET kills=strength WHERE id=0;");
    HordeTick(5,true);
    Test(LWHordeState[0]==3,"defeated horde enters durable recovery instead of respawning immediately");
    remaining=Scalar("SELECT remaining FROM lws_hordes WHERE id=0;");
    HordeTick(5);
    Test(Scalar("SELECT remaining FROM lws_hordes WHERE id=0;")==remaining,"horde progression pauses when the server has no humans");
    for(new s;s<ZCOUNT;s++)if(NPC_IsValid(Zombie[s])){
        NPC_Destroy(Zombie[s]);
        Zombie[s]=INVALID_PLAYER_ID;
        ZDomain[s]=0;
    }
    LivingTestClearBag(p);
    NightTransportTest(p,peer);
    Test(RaidEnter(p,0,false),"unfinished raid prepared for process restart");
    NPC_SetPos(p,PX[p],PY[p],PZ[p]);
    format(q,sizeof q,"UPDATE lws_raids SET remaining=456 WHERE id=0;");
    SQL(q);
    Test(SavePlayer(p)&&SavePlayer(peer),"living checkpoints include character positions and extension state");
    Auth[p]=false;
    Spawned[p]=false;
    Auth[peer]=false;
    Spawned[peer]=false;
    printf("LIVING SELFTEST COMPLETE healthy=%d",_:Healthy);
    return 1;
}
stock LivingRestartTest() {
    new p=NPC_Create("ZS_LivingResume");
    Test(NPC_IsValid(p),"restart native player");
    if(!NPC_IsValid(p))return 0;
    NPC_Spawn(p);
    Account[p]=Scalar("SELECT id FROM accounts WHERE name='__living';");
    Test(LoadCharacter(p),"living character loads after a real process restart");
    Auth[p]=true;
    Spawned[p]=false;
    Test(LWTier[0]==2&&LWStoryPhase==6,"settlement and completed shared campaign survive restart");
    Test(LivingRank(p,0)==3&&LivingRank(p,3)==3,"talent ranks survive restart");
    Test(LWEditCount==4&&IsValidObject(LWEditObjects[0][0]),"editor entities recreate after restart");
    Test(Scalar("SELECT count(*) FROM lws_editors;")==0,"revoked editor privileges remain revoked");
    Test(RaidPrepareLogin(p)&&RaidCurrent(p)==0&&Scalar("SELECT remaining FROM lws_raids WHERE id=0;")==456,"unfinished raid membership and remaining time survive restart");
    Test(RaidExit(p,true)&&World[p]==0,"resumed raid can return safely to the exterior");
    new before=LivingStock(0,0);
    StoryAdvance();
    Test(LivingStock(0,0)==before&&Scalar("SELECT count(*) FROM lws_story_claims;")==6,"restart cannot duplicate completed story rewards");
    Test(LWHordeState[0]==3,"defeated horde cooldown survives restart");
    NightResumeTest(p);
    Auth[p]=false;
    Spawned[p]=false;
    printf("LIVING RESTART COMPLETE healthy=%d",_:Healthy);
    return 1;
}
