stock RegionalSelfTest(p) {
    new usable,points;
    for(new i;i<sizeof FieldRouteSites;i++) {
        new count;
        for(new a;a<sizeof FieldRouteSites[];a++) {
            new s=FieldRouteSites[i][a];
            if(s<0) break;
            if(FieldRouteFoot[i]?FieldPointValid[s]:FieldRoadValid[s]) count++;
        }
        if(count>=3) usable++;
        points+=count;
    }
    printf("REGIONAL MAP: %d routes, %d usable route points",usable,points);
    Test(usable==sizeof FieldRouteSites,"each regional route has at least three ground-validated nodes");
    Test(TerminalShow(p,REGION_PAGE) && TerminalChoose(p,REGION_SF) && TerminalPage[p]==ROUTES_PAGE &&
        TerminalChoose(p,0) && FieldRoute[p]==3 && IsPlayerCheckpointActive(p),"native map selects a port route and places its first checkpoint");
    new step=FieldRouteStep[p];
    NPC_SetPos(p,FieldWaypointPos[p][0],FieldWaypointPos[p][1],FieldWaypointPos[p][2]);
    if(FieldRouteStep[p]==step) FieldAdvance(p);
    Test(FieldRouteStep[p]>step && FieldWaypointActive[p],"arriving in a regional checkpoint advances the route");
    Test(FieldSaveSignal(p,1) && !FieldSaveSignal(p,2) && FieldSelectSignal(p,Account[p],1,gettime()) &&
        FieldRoute[p]==0,"a rate-limited team mark becomes the new active waypoint");
    Test(!FieldSelectSignal(p,Account[p],1,gettime()-900),"an old team mark cannot redirect a route");
    FieldWaypointClear(p);
    new site=Scalar("SELECT min(id) FROM roadside_caches;");
    PX[p]=RoadCachePos[site][0];PY[p]=RoadCachePos[site][1];PZ[p]=RoadCachePos[site][2];
    NPC_SetPos(p,PX[p],PY[p],PZ[p]);
    Test(FieldObserve(p)!=0 && Scalar("SELECT count(*) FROM field_observations;")>0,
        "approaching a cache records durable reconnaissance");
    Test(HudSetPosition(p,2) && HudLoadPreference(p) && HudPosition[p]==2,"HUD position reloads independently from display mode");
    Test(HudSetPosition(p,0),"default HUD position can be restored");
    Test(FieldToggleLight(p) && IsPlayerAttachedObjectSlotUsed(p,FIELD_FLASH_SLOT) &&
        FieldToggleLight(p) && !IsPlayerAttachedObjectSlotUsed(p,FIELD_FLASH_SLOT),"flashlight uses an actual attached object and turns off");
    new incident=-1,q[230];
    for(new region;region<FIELD_REGIONS;region++) if(FieldIncidentKind(region)!=1 && FieldIncidentSite(region)>=0) {
        format(q,sizeof q,"SELECT count(*) FROM field_incident_claim WHERE region=%d AND cycle=%d;",region,FieldIncidentCycle());
        if(Scalar(q)>0) continue;
        incident=FieldIncidentSite(region);break;
    }
    new now=gettime();
    if(now%1800<1795) {
        Test(incident>=0 && BagSize(p)<19 && BeginPlayer(p) && FieldIncidentBonus(p,incident,1)==1 &&
            FieldIncidentBonus(p,incident,1)==0 && CommitPlayer(p,"regional_incident_fixture"),
            "regional incident reward is transactional and available only once in a cycle");
    }
}
stock CampSelfTest() {
    new actors,objects;
    for(new c;c<CAMP_COUNT;c++) {
        Test(CampObjectCount[c]>=24 && CampObjectCount[c]<=40,"camp has bounded scene budget");
        for(new i;i<CampObjectCount[c];i++) {
            Test(IsValidObject(CampObjects[c][i]),"camp prop created by actual object native");
            objects++;
        }
        for(new a;a<4;a++) {
            Test(IsValidActor(CampActors[c][a]) && IsActorInvulnerable(CampActors[c][a]),"camp staff created without consuming NPC slots");
            actors++;
        }
        for(new slot;slot<4;slot++) {
            new Float:x,Float:y,Float:z,Float:angle;
            Test(CampSpawnPoint(c,slot,x,y,z,angle)!=0 && CampAt(x,y,z)==c,"every camp spawn pad is inside its protected area");
            for(new i;i<CampObjectCount[c];i++) {
                new Float:a,Float:b,Float:d;
                GetObjectPos(CampObjects[c][i],a,b,d);
                Test((x-a)*(x-a)+(y-b)*(y-b)>4.0,"spawn pad clear of camp props");
            }
        }
    }
    Test(actors==12 && objects==90,"all three camp scenes load exactly once, with lamps managed by the electrical circuits");
    Test(CampAt(0.0,0.0,20.0)<0 && CampAt(CampPos[0][0],CampPos[0][1],CampPos[0][2]+20.0)<0,"camp protection has spatial and height limits");
    new bool:spawnSafe=true;
    for(new c;c<CAMP_COUNT;c++) for(new attempt;attempt<100;attempt++) {
        new Float:x,Float:y,Float:ground;
        if(InfectedSpawnPoint(CampPos[c][0],CampPos[c][1],CampPos[c][2],x,y,ground) && CampPerimeter(x,y)>=0) spawnSafe=false;
    }
    Test(spawnSafe,"infected spawn selection excludes every camp perimeter");
    Test(HudPercent(-5.0)==0 && HudPercent(45.1)==45 && HudPercent(140.0)==100,"HUD percentages clamp safely");
    new p=NPC_Create("ZS_CampHudProbe");
    Test(NPC_IsValid(p),"camp HUD native test actor");
    if(!NPC_IsValid(p)) return 0;
    NPC_Spawn(p);
    TestCharacter(p,"__campcheck");
    Test(FreshCampCharacter(p) && PrepareFirstCampSpawn(p),"new account gets a persisted random camp spawn");
    Test(CampAt(PX[p],PY[p],PZ[p])>=0 && Revision[p]==1,"first camp position is committed once");
    PX[p]=1500.0;
    PY[p]=-1400.0;
    PZ[p]=13.5;
    Test(SavePlayer(p) && LoadCharacter(p) && PrepareFirstCampSpawn(p) && PX[p]==1500.0,"reconnect keeps an existing saved position");
    NPC_SetPos(p,CampPos[0][0],CampPos[0][1],CampPos[0][2]);
    Spawned[p]=true;
    HP[p]=70.0;
    Test(IsCampProtected(p) && !Hurt(p,30.0,true) && HP[p]==70.0,"infected physical damage is rejected inside camp");
    Bleeding[p]=true;
    Fracture[p]=true;
    Infection[p]=40.0;
    Test(CampTreatment(p) && Cash[p]==450 && HP[p]==100.0 && !Bleeding[p] && !Fracture[p] && Infection[p]==40.0,"camp medic commits fee and wounds but preserves infection");
    Test(!CampTreatment(p) && Cash[p]==450,"full-health medic cannot charge twice");
    // Exercise the live default without any injected client renderer.
    Test(InfectedCone(0.0,0.0,22.0,32.0) && !InfectedCone(0.0,0.0,-22.0,32.0) &&
        !InfectedCone(0.0,0.0,65.0,32.0),"walkers detect a close forward target but not a distant or rear target");
    Test(InfectedSightRange(0,true,false,1)<14.0 && InfectedSightRange(0,false,true,1)<32.0 &&
        !InfectedGroundView(2480.0,-1668.0,13.4,2480.0,-1674.0,26.0),"crouching, night and vertical cover reduce detection");
    new fleet=Scalar("SELECT count(*) FROM road_vehicle_slots WHERE vehicle_id IS NOT NULL;");
    new natives;
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && IsValidVehicle(v)) natives++;
    printf("WORLD FLEET: %d roadside vehicles, %d active native vehicles",fleet,natives);
    Test(fleet>=65 && natives>=fleet,"road slots create many real native vehicles");
    new roadSlot=Scalar("SELECT min(id) FROM road_vehicle_slots WHERE vehicle_id IS NOT NULL;"),roadQuery[240];
    format(roadQuery,sizeof roadQuery,"SELECT vehicle_id FROM road_vehicle_slots WHERE id=%d;",roadSlot);
    new oldRoadID=Scalar(roadQuery),roadVehicle=CarByID(oldRoadID);
    if(roadVehicle!=INVALID_VEHICLE_ID) {
        new Float:rx,Float:ry,Float:rz,Float:ra;
        Test(RoadSpawnPoint(roadSlot,rx,ry,rz,ra) && !RoadSceneryClear(rx,ry,rz,5.5),
            "streamed props reserve a usable clearance around each road car slot");
        VDead[roadVehicle]=true;
        Test(SaveVehicle(roadVehicle),"destroyed road car is recorded");
        DestroyDeadCar(roadVehicle,oldRoadID);
        RoadFleetNext=0;
        Test(RoadFleet() && Scalar(roadQuery)==0,"vacant road slot waits before spawning a replacement");
        new updateRoad[180];
        format(updateRoad,sizeof updateRoad,"UPDATE road_vehicle_slots SET ready=0 WHERE id=%d;",roadSlot);
        SQL(updateRoad);
        Test(RoadFleet(true) && Scalar(roadQuery)>oldRoadID,"expired road slot gets a new car once");
    } else Test(false,"road slot points to an active native vehicle");

    Test(Scalar("SELECT count(*) FROM road_vehicle_slots JOIN vehicles ON vehicle_id=vehicles.id WHERE x>1100 AND y<(-650);")>=12 &&
        Scalar("SELECT count(*) FROM road_vehicle_slots JOIN vehicles ON vehicle_id=vehicles.id WHERE x<(-1600);")>=12 &&
        Scalar("SELECT count(*) FROM road_vehicle_slots JOIN vehicles ON vehicle_id=vehicles.id WHERE x>1000 AND y>750;")>=12,
        "road vehicles cover all three metropolitan areas");
    Test(Scalar("SELECT count(*) FROM roadside_caches;")>=24,"new scenery includes stocked searchable locations");
    new c=0;
    Test(IsValidObject(CampGateObject[c]) && !CampGatePassage(c,CampGateX[c],CampGateY[c],CampGateZ[c]+0.9),
        "fortified camp starts physically closed");
    Test(CampBlocksCrossing(CampGateX[c],CampGateY[c]-4.0,CampGateX[c],CampGateY[c]+2.0,CampGateZ[c]+0.9),
        "closed gate rejects an outside to inside crossing");
    NPC_SetPos(p,CampGateX[c],CampGateY[c]-4.0,CampGateZ[c]+0.9);
    Test(CampGateRequest(p,c) && GateReady[p]>=gettime()+5,"visitors wait for quarantine inspection");
    new slot=-1;
    for(new i;i<ZCOUNT;i++) if(!NPC_IsValid(Zombie[i])) {slot=i;break;}
    new infected=slot>=0?NPC_Create("ZS_GateInfectedProbe"):INVALID_PLAYER_ID;
    Test(NPC_IsValid(infected),"gate guard test creates a real infected NPC");
    if(NPC_IsValid(infected)) {
        NPC_Spawn(infected);
        NPC_SetPos(infected,CampGateX[c]+1.0,CampGateY[c]-7.0,CampGateZ[c]+0.9);
        Zombie[slot]=infected; ZDomain[slot]=0; ZCredited[slot]=false;
        Test(GateThreat(c)==infected,"guards detect the infected in the approach");
    }
    GateReady[p]=gettime()-1;TickCampGates();
    if(NPC_IsValid(infected)) {
        Test(NPC_IsDead(infected) && !GateRequest[p],"guards kill the infected and finish the same gate request");
        NPC_Destroy(infected);
        Zombie[slot]=INVALID_PLAYER_ID;
    }
    Test(CampGatePassage(c,CampGateX[c],CampGateY[c]+2.0,CampGateZ[c]+0.9) &&
        !CampGatePassage(c,CampGateX[c]+14.0,CampGateY[c]+2.0,CampGateZ[c]+0.9),"only the opened gate allows a crossing");
    CampGateUntil[c]=gettime()-1;
    NPC_SetPos(p,CampPos[0][0],CampPos[0][1],CampPos[0][2]);
    TickCampGates();
    new Float:north=CampPos[c][1]+CampHalfSize[c][1],Float:gateX=CampPos[c][0];
    Test(SQL("UPDATE camp_security SET integrity=0,lit=0 WHERE camp=0;") && LoadCampSecurity() && !CampSpawnReady(c),"jammed camp is excluded from preferred spawn");
    NPC_SetPos(p,gateX,north-2.0,CampExitZ[c]+0.9);
    Test(CampGateRequest(p,CAMP_COUNT) &&
        CampGateCrossingAllowed(c,-1,gateX,north+2.0,CampExitZ[c]+0.9) &&
        !CampGateCrossingAllowed(-1,c,gateX,north-2.0,CampExitZ[c]+0.9),"jammed camp emergency gate permits only outbound crossings");
    Test(CampRepairStage(c) && LoadCampSecurity() && CampIntegrity[c]==100 && CampLit[c],"gate repair persists and restores light");
    CampExitUntil[c]=gettime()-1;TickCampGates();
    NPC_SetPos(p,CampPos[0][0],CampPos[0][1],CampPos[0][2]);
    new bool:used[sizeof WorldLocation];
    new intro=RoadCacheNearest(CampPos[c][0],CampPos[c][1],used,1400.0),stage,target;
    Test(FieldIntroStart(p,intro) && FieldIntroRead(p,stage,target) && stage==1 && target==intro,"first expedition saves the route");
    if(intro>=0) {
        NPC_SetPos(p,RoadCachePos[intro][0],RoadCachePos[intro][1],RoadCachePos[intro][2]);
        Test(TakeRoadCache(p,intro) && FieldIntroRead(p,stage,target) && stage==2 && !FieldIntroFinish(p),
            "first expedition cache advances the route atomically and requires return");
    }
    NPC_SetPos(p,CampPos[0][0],CampPos[0][1],CampPos[0][2]);
    new picks=LockpickCount(p);
    Test(FieldIntroFinish(p) && !FieldIntroFinish(p) && LockpickCount(p)==picks+1,"first expedition reward can be claimed only once");
    new cycle,camp,site,progress,needed,due,cooldown;
    Test(FieldJobRead(4,cycle,camp,site,progress,needed,due,cooldown) && needed==2 &&
        FieldJobWaypoint(4,cycle,camp,site,1)!=site && !FieldJobVisit(p,4,cycle+1,false),
        "convoy recon has distinct stops and rejects a stale selection");
    Test(FieldJobVisit(p,4,cycle,false) && !FieldJobFinish(p,4,cycle,false) && FieldJobVisit(p,4,cycle,false) &&
        FieldJobFinish(p,4,cycle,false) && !FieldJobFinish(p,4,cycle,false),"shared field job rewards two-stop progress once");
    new cache=Scalar("SELECT min(id) FROM roadside_caches;");
    if(cache==intro) cache=Scalar("SELECT id FROM roadside_caches ORDER BY id LIMIT 1 OFFSET 1;");
    NPC_SetPos(p,RoadCachePos[cache][0],RoadCachePos[cache][1],RoadCachePos[cache][2]);
    Test(TakeRoadCache(p,cache) && !TakeRoadCache(p,cache),"roadside loot is committed once per cooldown");
    new beforeBody=BagSize(p);
    InfectedBodyDrop(3,RoadCachePos[cache][0],RoadCachePos[cache][1],RoadCachePos[cache][2]);
    new corpseSerial=BodySerial[0];
    Test(InfectedBodyTake(p,0,corpseSerial) && !InfectedBodyTake(p,0,corpseSerial) && BagSize(p)==beforeBody+1,
        "infected loot cannot be collected twice");
    NPC_SetPos(p,CampPos[0][0],CampPos[0][1],CampPos[0][2]);
    Test(HudCreate(p) && !RichInterface[p],"player starts with the compatible HUD");
    Hunger[p]=25.0;
    HudUpdate(p);
    new simple[24];
    PlayerTextDrawGetString(p,SurvivalHUD[p][4],simple,sizeof simple);
    Test(!strcmp(simple,"25%") && IsPlayerTextDrawVisible(p,SurvivalHUD[p][4]) &&
        !IsPlayerTextDrawVisible(p,SurvivalHUD[p][0]),"compatible HUD sends native numbers with no empty banner");
    Test(TabletOpen(p) && GetPlayerDialogID(p)==TERMINAL_LIST && TerminalListCount[p]==15,"default tablet opens the real native dialog");
    new DIALOG_STYLE:style,heading[128],body[4096],accept[40],back[40];
    Test(GetPlayerDialogData(p,style,heading,sizeof heading,body,sizeof body,accept,sizeof accept,back,sizeof back) &&
        style==DIALOG_STYLE_TABLIST_HEADERS && heading[0]==0xC5 && body[0]==0xD0 &&
        !IsValidPlayerTextDraw(p,TerminalDraw[p][0]),"Cyrillic table reaches the dialog without building a blank panel");
    TerminalListResponse(p,TERMINAL_LIST,true,0);
    Test(TerminalPage[p]==FIELD_INTRO_PAGE,"current objective is first in the Russian tablet");
    TerminalClose(p);TabletOpen(p);
    TerminalListResponse(p,TERMINAL_LIST,true,1);
    Test(TerminalPage[p]==1 && TerminalListCount[p]==13,"default backpack opens with populated actions");
    TerminalListResponse(p,TERMINAL_LIST,true,0);
    Test(TerminalPage[p]==10 && TerminalListCount[p]>1,"default inventory can open item actions");
    TerminalListResponse(p,TERMINAL_LIST,false,-1);
    Test(!TerminalOpen[p],"closing the native dialog returns to gameplay");
    NPC_SetPos(p,CampPos[0][0]+7.0,CampPos[0][1]-6.0,CampPos[0][2]);
    Test(InteractionOpen(p) && GetPlayerDialogID(p)==TERMINAL_LIST && TerminalPage[p]==22 && TerminalListCount[p]>1,
        "Alt opens a populated native interaction dialog");
    TerminalClose(p);
    Test(HudProbeBegin(p) && !RichInterface[p] && !HudProbeAccept(p,HudProbeNonce[p]+1),
        "normal UI stays available until the graphics probe is acknowledged");
    Test(HudProbeAccept(p,HudProbeNonce[p],true,true) && RichInterface[p] && StreetDetailedEffects[p] && StreetEffectsReady[p] && !HudProbeNonce[p],
        "verified client switches to graphical HUD automatically");
    Test(HudCreate(p) && IsValidPlayerTextDraw(p,SurvivalHUD[p][0]),"graphical HUD created through actual natives");
    Hunger[p]=80.0;
    HudUpdate(p);
    Test(IsPlayerTextDrawVisible(p,SurvivalHUD[p][4]),"graphical HUD shows healthy stats too");
    Hunger[p]=25.0;
    Thirst[p]=60.0;
    Infection[p]=40.0;
    HudUpdate(p);
    new value[64];
    PlayerTextDrawGetString(p,SurvivalHUD[p][4],value,sizeof value);
    Test(!strcmp(value,"!ZSU!25%"),"HUD displays numeric needs without game-text banners");
    PlayerTextDrawGetString(p,SurvivalHUD[p][6],value,sizeof value);
    Test(!strcmp(value,"!ZSB!0:25:160"),"HUD publishes the target value and width for smooth frame-based animation");
    DownUntil[p]=gettime()+60;
    HudUpdate(p);
    PlayerTextDrawGetString(p,SurvivalHUD[p][2],value,sizeof value);
    Test(strfind(value,"!ZSU!Ранен")==0,"downed countdown uses the compact HUD");
    DownUntil[p]=0;
    ZKind[7]=1;
    ZScreamAfter[7]=0;
    Test(!ScreamInfected(7,p,CampPos[0][0],CampPos[0][1],CampPos[0][2]),"screamer cannot target a protected camp");
    NPC_SetPos(p,1400.0,-1400.0,13.5);
    ScreamNoticeAfter[p]=0;
    Test(!ScreamInfected(7,p,1400.0,-1400.0,13.5) && ZScreamWindup[7]>gettime(),"screamer telegraphs its call before attracting the group");
    ZScreamWindup[7]=gettime()-1;
    Test(ScreamInfected(7,p,1400.0,-1400.0,13.5)!=0,"screamer can call once its warning completes");
    HudUpdate(p);
    Test(IsPlayerTextDrawVisible(p,SurvivalHUD[p][16]),"active threat notice is visible");
    new after=ScreamNoticeAfter[p];
    ZKind[17]=1;
    ZScreamAfter[17]=0;
    Test(!ScreamInfected(17,p,1400.0,-1400.0,13.5) && ScreamNoticeAfter[p]==after,"multiple screamers share one player warning cooldown");
    HudNoticeUntil[p]=gettime()-1;
    HudUpdate(p);
    Test(!IsPlayerTextDrawVisible(p,SurvivalHUD[p][16]),"expired threat notice is removed");
    new Float:ground,Float:tx,Float:ty,Float:tz;
    Test(TerrainHeight(2480.0,-1668.0,ground) && floatabs(ground-12.33)<0.02,"one-metre terrain reads known Grove ground");
    Test(!TerrainHeight(3000.0,0.0,ground),"terrain rejects map boundaries safely");
    TerrainHeight(1400.0,-1400.0,ground);NPC_SetPos(p,1400.0,-1400.0,ground+2.0);
    Test(GroundInfected(p),"infected ground correction accepts a small step");NPC_GetPos(p,tx,ty,tz);
    Test(floatabs(tz-ground-0.9)<0.02,"infected feet are positioned on terrain rather than player height");
    NPC_SetPos(p,1400.0,-1400.0,ground+15.0);Test(!GroundInfected(p),"airborne infected are rejected rather than left flying");NPC_SetPos(p,1400.0,-1400.0,ground+0.9);
    Test(TerminalShow(p) && TerminalRows[p]==12 && TerminalOpen[p],"native survivor terminal opens twelve action cards");
    new PlayerText:card=TerminalDraw[p][6];Test(IsValidPlayerTextDraw(p,card) && IsPlayerTextDrawVisible(p,card),"terminal cards are actual visible player textdraws");
    Test(!TerminalChoose(p,12) && !TerminalChoose(p,-1),"forged terminal selections are rejected");
    OnPlayerClickPlayerTextDraw(p,TerminalDraw[p][45]);
    Test(TerminalPage[p]==1 && TerminalRows[p]==12,"backpack tab opens without chat commands");
    Test(TerminalChoose(p,0) && TerminalPage[p]==10,"backpack item opens contextual actions");
    TerminalChoose(p,1);new revision=Revision[p];TerminalResponse(p,TERMINAL_INPUT,true,"-1");
    Test(Revision[p]==revision && !TerminalInputKind[p],"invalid transfer quantity cannot mutate a save");
    TerminalShow(p);TerminalClose(p);Test(!IsValidPlayerTextDraw(p,card) || !TerminalOpen[p],"terminal closes and releases native UI resources");
    new bool:allPages=true;
    for(new page;page<=21;page++) {if(!TerminalShow(p,page) || TerminalRows[p]>12) allPages=false;TerminalClose(p);}
    Test(allPages,"all terminal sections fit the bounded native interface");
    Test(TerminalShow(p,TABLET_MAP_PAGE) && TabletMarkerCount[p]>=10 && TabletMarkerCount[p]<=TABLET_MARKERS,"map builds bounded real markers");
    OnPlayerClickPlayerTextDraw(p,TerminalDraw[p][TABLET_MAP_FIRST]);
    Test(!TerminalOpen[p] && !strcmp(HudNoticeText[p],"Лагерь отмечен на радаре"),"map camp marker sets a waypoint");
    TerminalShow(p,0);
    Test(TerminalChoose(p,0) && TerminalPage[p]==FIELD_INTRO_PAGE,"tablet home opens the current field objective");
    Test(TerminalChoose(p,0) && !TerminalOpen[p] && !strcmp(HudNoticeText[p],"Маршрут к цели отмечен"),"finished guide tracks the live campaign objective");
    Test(HudSetPreference(p,1) && HudScale(p)>1.0,"large HUD scales native labels");
    HudPreference[p]=0;
    HudLoadPreference(p);
    Test(HudPreference[p]==1,"HUD preference reloads from the account save");
    new cpText[24];ToClientRussian("Привет, Ёж! →",cpText,sizeof cpText);
    Test(cpText[0]==0xCF && cpText[1]==0xF0 && cpText[8]==0xA8 && cpText[12]=='>',"UTF-8 source carries complete Cyrillic bytes into native dialogs");
    Test(RuTitle[0]==0xCF && HudSetRussian(p,true),"Russian menu uses the expected SA-MP dialog encoding");
    HudRussian[p]=false;
    HudLoadPreference(p);
    Test(HudRussian[p] && HudPreference[p]==1,"menu language and HUD scale are persisted independently");
    HudSetRussian(p,false);
    HudSetPreference(p,0);
    TickWasteland(p,true);new sceneCount=WasteCount[p];Test(sceneCount>0 && sceneCount<=WASTE_OBJECTS,"wasteland streams a bounded scene on actual player-object natives");
    TickWasteland(p);Test(WasteCount[p]==sceneCount,"unchanged world cell does not duplicate objects");ClearWasteland(p);Test(WasteCount[p]==0,"world stream-out cleans its owned objects");
    InteractionSelfTest(p);
    RegionalSelfTest(p);
    new PlayerText:old=SurvivalHUD[p][0];
    HudDestroy(p);
    Test(!IsValidPlayerTextDraw(p,old),"HUD resources are destroyed on disconnect");
    CampArmorySelfTest(p);
    StreetLootSelfTest(p);
    StreetGraphicsSelfTest(p);
    ArchitectureSelfTest(p);
    // The temporary integration world reopens this account to verify the route.
    Auth[p]=false;
    Spawned[p]=false;
    DownUntil[p]=0;
    NPC_Destroy(p);
    return 1;
}


stock CampArmorySelfTest(p) {
    new cash=Cash[p],ammo;
    new slot=_:GetWeaponSlot(WEAPON_COLT45);
    NPC_SetPos(p,1400.0,-1400.0,13.5);
    Test(!CampArmoryBuy(p,0) && Cash[p]==cash,"armory checks that the player is at the trader");
    new Float:x,Float:y,Float:z;GetActorPos(CampActors[0][0],x,y,z);
    NPC_SetPos(p,x,y,z);
    Test(InteractionOpen(p) && InteractionKind[p]==2 && InteractionID[p]==0 &&
        TerminalChoose(p,1) && TerminalPage[p]==CAMP_ARMORY_PAGE,
        "Alt at the trader opens the armory menu");
    Test(TerminalChoose(p,1) && ArmoryOwned(p,slot,ammo)==22 && ammo==24 && Cash[p]==cash-90,
        "menu purchases a pistol and saves the charged cash and ammunition");
    Test(CampArmoryBuy(p,0) && ArmoryOwned(p,slot,ammo)==22 && ammo==48 && Cash[p]==cash-114,
        "buying the same offer restocks ammunition at the refill price");
    Test(!CampArmoryBuy(p,-1) && !CampArmoryBuy(p,99) && Cash[p]==cash-114,
        "armory rejects invalid offers without spending money");
    TerminalClose(p);InteractionReset(p);
}

stock StreetLootSelfTest(p) {
    new peer=NPC_Create("ZS_StreetSearchProbe");
    Test(NPC_IsValid(peer),"street search test creates a second player");
    if(!NPC_IsValid(peer)) return 0;
    NPC_Spawn(peer);
    Account[peer]=Scalar("SELECT id FROM accounts WHERE name='__peer';");
    Test(Account[peer]>0 && LoadCharacter(peer),"street search reuses a second saved account");
    Auth[peer]=true;
    Spawned[peer]=true;
    new Float:x=1400.0,Float:y=-1400.0,Float:ground,Float:secondGround;
    TerrainHeight(x,y,ground);
    TerrainHeight(x+5.0,y,secondGround);
    NPC_SetPos(p,x,y,ground+0.9);
    NPC_SetPos(peer,x,y,ground+0.9);
    new kind,id,stamp;
    Test(InteractionPick(peer,kind,id,stamp) && kind==16,"ordinary outdoor ground offers street search through Alt");
    new before=BagSize(peer);
    StreetStart(peer);
    Test(StreetSearching[peer] && !StreetTick(peer) && BagSize(peer)==before,"street search requires time before granting loot");
    NPC_SetPos(peer,x+5.0,y,secondGround+0.9);
    StreetTick(peer);
    Test(!StreetSearching[peer] && BagSize(peer)==before,"walking away cancels street search without consuming the stock");
    NPC_SetPos(peer,x,y,ground+0.9);
    StreetStart(peer);
    StreetStart(p);
    Test(StreetSearching[peer] && StreetSearching[p],"both players can start before one claims the shared stock");
    StreetSearchAt[peer]=GetTickCount()-STREET_SEARCH_MS;
    StreetSearchAt[p]=GetTickCount()-STREET_SEARCH_MS;
    new hostBag=BagSize(p),stage,site;
    StreetTick(peer);
    StreetTick(p);
    Test(BagSize(peer)==before+1 && ItemQty(peer,10)==1 && FieldIntroRead(peer,stage,site) && stage==2,
        "first street sweep grants a bandage and saves the return objective");
    Test(BagSize(p)==hostBag && StreetRest(p,StreetCell(p))>0,
        "second player cannot claim the same street stock");
    NPC_SetPos(peer,CampPos[0][0],CampPos[0][1],CampPos[0][2]);
    Test(StreetCell(peer)<0 && FieldIntroFinish(peer) && !FieldIntroFinish(peer),
        "street objective hands in once and camp ground is excluded from street search");
    Auth[peer]=false;Spawned[peer]=false;
    NPC_Destroy(peer);
    return 1;
}


stock StreetGraphicsSelfTest(p) {
    new zones[5],Float:z;
    for(new s;s<sizeof StreetScene;s++) if(StreetSceneGround(s,z)) zones[StreetScene[s][StreetRegion]]++;
    Test(zones[REGION_LS]>=4 && zones[REGION_SF]>=1 && zones[REGION_LV]>=2 &&
        zones[REGION_DESERT]>=1 && zones[REGION_RURAL]>=2,"street scenery has usable ground across all five regions");
    new bool:wholeRoute=true;
    for(new stop;stop<sizeof GroveStops;stop++) if(!StreetSceneGround(GroveStops[stop],z)) wholeRoute=false;
    Test(wholeRoute && StreetSceneGround(0,z),"all Grove comparison waypoints sit on native terrain");
    NPC_SetPos(p,StreetScene[0][StreetX],StreetScene[0][StreetY],z+0.9);
    Capture(p);ClearWasteland(p);StreamStreetScenes(p,PX[p],PY[p],PZ[p]);
    Test(WasteCount[p]>=8 && WasteCount[p]<=WASTE_OBJECTS,"Grove approach streams the authored roadside props");
    ClearWasteland(p);
    new text[760],count;
    VisualStreetEmit(p,text,sizeof text,count,REGION_LS,9,8,23);
    Test(strfind(text,"10,")==0 && strfind(text,";11,")>=0 &&
        strfind(text,";15,")>=0 && strfind(text,";18,")>=0 && count<=VFX_SLOTS,"Grove approach streams lamps, wet road and puddles at night");
    new old=ClimateStep,now=gettime();
    ClimateStep=2;
    Test(VisualWet(REGION_LS,now)==9 && VisualWet(REGION_DESERT,now)==0,"rain saturates the city without wetting the sand");
    ClimateStep=0;VisualDryAt[REGION_LS]=now+164;
    Test(VisualWet(REGION_LS,now)==5 && VisualWet(REGION_LS,now+164)==0,"street wetness fades over time after rain");
    VisualDryAt[REGION_LS]=0;ClimateStep=old;
}


stock ArchitectureSelfTest(p) {
    new seen[5],total;
    for(new i;i<sizeof ArchitectureSites;i++) if(ArchitectureValid[i]) {
        new s=ArchitectureSites[i][ArchStreet];
        seen[StreetScene[s][StreetRegion]]++;total++;
    }
    printf("ARCHITECTURE: %d ground-validated placements (%d/%d/%d/%d/%d)",total,seen[0],seen[1],seen[2],seen[3],seen[4]);
    Test(total>=15 && seen[0]>0 && seen[1]>0 && seen[2]>0 && seen[3]>0 && seen[4]>0,
        "landmarks have verified non-road placements in all five regions");
    new text[380];
    Test(MarkArchitectureLeg(p,REGION_LS,0),"Grove architecture tour opens its first checkpoint");
    NPC_SetPos(p,FieldWaypointPos[p][0],FieldWaypointPos[p][1],FieldWaypointPos[p][2]);
    Capture(p);
    Test(ArchitectureSignal(p,text,sizeof text)>0 && strfind(text,"!ZSA!0,0;")==0,"Grove sends bounded architecture to the client");
    Test(AdvanceArchitectureTour(p) && ArchitectureTourLeg[p]==1,"architecture tour advances to the next waypoint");
    FieldWaypointClear(p);ArchitectureTour[p]=0;
    BuildWorkshopDecor(p,2480.0,-1730.0,13.3);
    Test(WorkshopDecorCount[p]==9,"private garage creates all its decor with native player objects");
    ClearWorkshopDecor(p);
    Test(WorkshopDecorCount[p]==0,"garage removes its owned scenery on exit");
}
