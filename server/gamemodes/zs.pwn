#define MAX_PLAYERS 50
#include <open.mp>
#pragma dynamic 65536
#define HUMAN_LIMIT 10
#define ZCOUNT 40
#define COLOR 0xAADDFFFF
#define BAD 0xFF8888FF
#define ITEMS 12
#define FIELD_DRIVE 1
#define FIELD_TRUNK 2
#define FIELD_BOTH 3
new VFieldBuild[MAX_VEHICLES],VFleetCamp[MAX_VEHICLES];
#define LOGIN_DIALOG 100
new DB:Database;
new bool:Healthy=true;
new bool:Auth[MAX_PLAYERS], bool:Spawned[MAX_PLAYERS];
new Account[MAX_PLAYERS], Revision[MAX_PLAYERS], Attempts[MAX_PLAYERS], Generation[MAX_PLAYERS], Joined[MAX_PLAYERS];
new Float:PX[MAX_PLAYERS],Float:PY[MAX_PLAYERS],Float:PZ[MAX_PLAYERS],Float:PA[MAX_PLAYERS];
new Float:HP[MAX_PLAYERS],Float:Armour[MAX_PLAYERS],Float:Hunger[MAX_PLAYERS],Float:Thirst[MAX_PLAYERS],Float:Infection[MAX_PLAYERS];
new bool:Bleeding[MAX_PLAYERS],bool:Fracture[MAX_PLAYERS];
new WeaponPendingUntil[MAX_PLAYERS][13];
new InteractionKind[MAX_PLAYERS],InteractionID[MAX_PLAYERS],InteractionStamp[MAX_PLAYERS];
new Cash[MAX_PLAYERS],XP[MAX_PLAYERS][3],Inside[MAX_PLAYERS],World[MAX_PLAYERS];
new bool:LivingReady;
new bool:RichInterface[MAX_PLAYERS],bool:StreetEffectsReady[MAX_PLAYERS],bool:StreetDetailedEffects[MAX_PLAYERS],bool:ArchitectureReady[MAX_PLAYERS];
new LWTier[3],LWDefense[3],LWMorale[3],LWHeat[3],LWPerks[MAX_PLAYERS][4];
new LWCampChoice[MAX_PLAYERS],LWChoice[MAX_PLAYERS],LWOffset[MAX_PLAYERS];
new LWHordeState[3],LWHordeTarget[3],LWHordeStrength[3],LWHordeKills[3],LWHordeEpoch[3];
new Float:LWHordePos[3][3];
new ZKind[ZCOUNT];
new ZDomain[ZCOUNT],ZGroup[ZCOUNT],ZLocal[ZCOUNT];
new LWRaidSite[MAX_PLAYERS],LWRaidCycle[MAX_PLAYERS],LWRaidSearch[MAX_PLAYERS],LWRaidSearchAt[MAX_PLAYERS],LWRaidSearchGeneration[MAX_PLAYERS];
new LWInputKind[MAX_PLAYERS],LWInputItem[MAX_PLAYERS],SpawnShieldUntil[MAX_PLAYERS];
new Search[MAX_PLAYERS], SearchStarted[MAX_PLAYERS], LastVehicle[MAX_PLAYERS];
new const ItemNames[ITEMS][]={"food","water","medkit","vaccine","fuel","wood","scrap","parts","tools","cloth","bandage","splint"};
forward bool:ModLoad(v);
forward bool:ModCheckpoint(v);
forward ModMarkSaved(v);
forward bool:ModStageDraft(p,v);
forward ModResetDraft(p,v);
forward ModCompare(p,v,text[],size);
forward ModWorkshopResponse(p,dialogid,response,item);
forward ModShowSlots(p);
forward Float:ModFuel(v);
forward Float:ModPayloadFuel(v,capacity);
forward Float:ModTyreFactor(v);
forward Float:ModSpringFactor(v);
forward Float:ModCargoWear(v);
forward ModTrialTick(p);
forward Float:ModPull(v);
forward ModCargo(v);
forward ModNoise(v,base);
forward Float:ModTankFill(v);
forward Float:ModBatteryRate(v);
forward Float:ModHeat(v);
forward Float:ModArmorFactor(v);
forward ModImpact(v,Float:loss);
forward ModTravel(v,Float:distance,bool:rough,bool:tow,load);
forward bool:ModMedic(v);
forward bool:ModStageFinding(p,site);
forward ModAppendFinding(p,text[],size);
forward bool:FieldCanManage(p,v);
forward bool:LoadFieldVehicle(v);
forward bool:FieldRescueDrive(p,v);
forward bool:FieldHasRole(p,v,rights);
forward bool:CanUseCarTrunk(p,v);
forward bool:FieldCanService(p,v);
forward FieldSpareCount(p);
forward Float:FieldFuelFactor(v);
forward FieldNoiseRadius(v);
forward FieldCargoBonus(v);
forward FieldCargoChange(v,change);
forward bool:FieldIsTowing(v);
forward FieldTowVehicleGone(v);
forward FieldTowTick();
forward FieldObserveOwned(p);
forward bool:FieldLocateOwned(p,stable);
forward bool:FieldStageTyres(v);
forward bool:FieldSetTyreMask(v,mask);
forward FieldDriveWear(v,Float:x,Float:y,Float:distance);
forward FieldRangeKm(v,build);
forward InfectedFootsteps(p);
forward MarkNearestRoadCar(p);
forward MarkCampEntrance(p,c,bool:notify=true);
forward CampBoundaryXY(Float:x,Float:y);
forward bool:FieldStageCache(p,site);
forward IntroStreetDone(p);
forward IntroSpawnHint(p);
forward IntroCrossingHint(p,c);
forward bool:FieldAidStage(helper,target);
forward FieldJobsTick();
forward FieldDiscoverNearby(p);
forward bool:FieldWaypoint(p,Float:x,Float:y,Float:z,Float:radius,const name[]="Отмеченная точка");
forward FieldObserve(p);
forward FieldRouteCheck(p);
forward FieldLocalWeather(p);
forward BlackoutRefresh();
forward VisualTick();
forward VisualTravel(v,region,Float:distance);
forward VisualCarClear(v);
forward ResetVisualPlayer(p);
forward BlackoutCargoSpace(v);
forward WorldCargoSpace(v);
forward BlackoutFuelTick();
forward bool:RaidEnter(p,site,bool:place=true,bool:service=false);
forward bool:BlackoutLamp(p,v,mode);
forward bool:InteractionCandidate(playerid,Float:x,Float:y,Float:z,Float:range,&Float:best);
forward bool:BlackoutLine(c,bit);
forward bool:BlackoutCircuit(c,bit);
forward BlackoutHour();
forward bool:BlackoutNight(hour);
forward BlackoutWeather(region,step);
forward BlackoutNear(p,&kind,&id,&stamp,&Float:best);
forward BlackoutTargetCards(p,kind,id);
forward Float:BlackoutVision(p,Float:range,bool:night);
forward BlackoutVehicleTick();
forward BlackoutVehicleReset(v);
forward BlackoutShaderState(p,region,weather,hour);
forward BlackoutShaderReset(p);
forward FieldHudUpdate(p);
forward FieldIncidentBonus(p,site,item);
forward bool:FieldIncidentNear(Float:x,Float:y,Float:z);
forward bool:NightCheckpoint(p);
forward bool:NightVehicleCheckpoint(v);
forward NightTrunkSpace(v);
forward bool:NightRead();
forward bool:NightDockArea(Float:x,Float:y);
forward bool:NightDockGuards(site);
forward NightTickPlayer(p);
forward NightShowRoom(p);
forward NightHideRoom(p);
forward bool:CampSpawnReady(c);
forward InfectedBodyTick();
forward InfectedBodyDrop(kind,Float:x,Float:y,Float:z);
forward bool:LivingRadioEvent(p);
forward bool:LivingEvacEvent(p);
forward LivingRank(p,kind);
forward bool:LivingLoadPerks(p);
forward HudLoadPreference(p);
forward TabletOpen(p);
forward SetInterfaceMode(p,bool:graphics);
forward OpenRussianTablet(p);
forward bool:RaidPrepareLogin(p);
forward RaidCurrent(p);
forward WorldZoneAt(Float:x,Float:y,Float:z);
forward WorldRefugeAt(Float:x,Float:y,Float:z,Float:radius=45.0);
forward WorldRefugeSpawn(p);
forward bool:LivingProtectedAt(Float:x,Float:y,Float:z);
forward bool:CampBlocksCrossing(Float:x,Float:y,Float:tx,Float:ty,Float:z);
forward LivingNoise(Float:x,Float:y,Float:z,Float:radius);
forward RaidNPCStep(slot);
forward HordeNearestTarget(slot,&Float:x,&Float:y,&Float:z);
forward bool:LivingEvent(kind,const source[],account=0);
forward LivingMenuCards(p,page);
forward LivingMenuAction(p,const action[]);
forward EditorCancel(p);
forward RaidInteract(p,&target);
forward bool:SQL(const query[]);
forward bool:Rollback();
forward bool:HasCarKey(playerid,v);
forward bool:CarAccess(playerid,v);
forward Float:RefuelAmount(v);
forward bool:AdvanceRadio(now);
forward bool:TeamNear(helper,target,Float:range=3.0);
forward bool:BeginPlayer(playerid);
forward bool:Buy(playerid,item);
forward Message(playerid,bool:ok);
forward bool:PrepareFirstCampSpawn(playerid);
forward HudUpdate(playerid);
forward InteractionHint(playerid);
forward InteractionOpen(playerid);
forward InteractionCards(playerid);
forward InteractionTargets(p);
forward bool:InteractionTargetAction(p,const action[]);
forward bool:InteractionValid(playerid);
forward InteractionReset(playerid);
forward bool:IsTerminalOpen(playerid);
forward TerminalShow(playerid,page=0);
forward TerminalClose(playerid,bool:cursor=true);
forward TerminalResponse(playerid,dialogid,response,const inputtext[]);
forward ClearWasteland(playerid);
forward bool:IsCampProtected(playerid);
forward bool:CommitPlayer(playerid,const action[],const details[]="");
new const ItemLabels[ITEMS][]={"еда","вода","аптечка","вакцина","топливо","дерево","лом","детали","инструменты","ткань","бинт","шина"};
#include "modules/russian_ui.inc"
#include "modules/world_rules.inc"
#include "modules/storage.inc"
#include "modules/schema.inc"
#include "modules/skills.inc"
#include "modules/crafting.inc"
#include "modules/wounds.inc"
#include "modules/vehicles.inc"
#include "modules/vehicle_upgrades.inc"
#include "modules/vehicle_keys.inc"
#include "modules/vehicle_tuning.inc"
#include "modules/bases.inc"
#include "modules/terrain.inc"
#include "modules/camps.inc"
#include "modules/camp_armory.inc"
#include "modules/hud.inc"
#include "modules/vehicle_garage.inc"
#include "modules/districts.inc"
#include "modules/expeditions.inc"
#include "modules/world_locations.inc"
#include "modules/regional_data.inc"
#include "modules/road_fleet.inc"
#include "modules/road_caches.inc"
#include "modules/field_intro.inc"
#include "modules/street_loot.inc"
#include "modules/noise.inc"
#include "modules/facilities.inc"
#include "modules/climate.inc"
#include "modules/traces.inc"
#include "modules/team.inc"
#include "modules/survival.inc"
#include "modules/world_events.inc"
#include "modules/radio.inc"
#include "modules/evacuation.inc"
#include "modules/infected_types.inc"
#include "modules/infected_loot.inc"
#include "modules/camp_security.inc"
#include "modules/camp_gates.inc"
#include "modules/hordes.inc"
#include "modules/wasteland.inc"
#include "modules/living_schema.inc"
#include "modules/living_core.inc"
#include "modules/living_raids.inc"
#include "modules/living_hordes.inc"
#include "modules/living_story.inc"
#include "modules/living_editor.inc"
#include "modules/field_jobs.inc"
#include "modules/night_convoy.inc"
#include "modules/regional_routes.inc"
#include "modules/vehicle_fieldwork.inc"
#include "modules/workshop_parts.inc"
#include "modules/vehicle_operations.inc"
#include "modules/workshop_trials.inc"
#include "modules/blackout.inc"
#include "modules/architecture.inc"
#include "modules/world_graphics.inc"
#include "modules/commands.inc"
#include "modules/terminal.inc"
#include "modules/interaction.inc"
#include "modules/tablet_ru.inc"
#include "modules/living_runtime.inc"
#include "modules/living_menu.inc"
#include "modules/selftest.inc"
#include "modules/coop_selftest.inc"
#include "modules/campaign_selftest.inc"
#include "modules/motor_selftest.inc"
#include "modules/interaction_selftest.inc"
#include "modules/camp_selftest.inc"
#include "modules/living_selftest.inc"
#include "modules/workshop_selftest.inc"
#include "modules/blackout_selftest.inc"
#include "modules/vehicle_field_selftest.inc"
#include "modules/launcher_control.inc"
main() {}
public OnGameModeInit() {
    SetGameModeText("Zombie Survival Co-op / 10");
    SetServerRule("coop_humans", "0"); SetServerRule("coop_human_limit", "10");
    SetServerRule("coop_npcs", "0"); SetServerRule("coop_version", "0.29.2"); SetServerRule("coop_state", "ready");
    UsePlayerPedAnims(); ManualVehicleEngineAndLights(); DisableInteriorEnterExits(); EnableStuntBonusForAll(false);
    Database=DB_Open("survival.sqlite");
    if (!Database) { print("FATAL: cannot open survival.sqlite"); SendRconCommand("exit"); return 0; }
    if (!SQL("PRAGMA foreign_keys=ON;") || !SQL("PRAGMA journal_mode=WAL;") || !SQL("PRAGMA synchronous=FULL;") || !SQL("PRAGMA busy_timeout=5000;")) return 0;
    new DBResult:r=DB_ExecuteQuery(Database,"PRAGMA user_version;");
    new version=DB_GetFieldInt(r); DB_FreeResultSet(r);
    if(version>=1 && version<=4) { print("ZS MIGRATION REQUIRED: use python start.py or manage.py init for a verified backup and migration."); SendRconCommand("exit"); return 0; }
    if (version>5 || !Storage_Migrate()) { FailClosed("Unsupported schema/migration failure"); return 0; }
    if(!LivingSchema()) {FailClosed("Living extension migration");return 0;}
    for(new i;i<ZCOUNT;i++) Zombie[i]=INVALID_PLAYER_ID;
    for(new p;p<MAX_PLAYERS;p++) {AidTarget[p]=INVALID_PLAYER_ID;CarriedBy[p]=INVALID_PLAYER_ID;}
    new DBResult:check=DB_ExecuteQuery(Database,"PRAGMA integrity_check;");
    new integrity[32]; DB_GetFieldString(check,0,integrity,sizeof integrity); DB_FreeResultSet(check);
    check=DB_ExecuteQuery(Database,"PRAGMA foreign_key_check;"); new broken=DB_GetRowCount(check); DB_FreeResultSet(check);
    if(strcmp(integrity,"ok") || broken) { FailClosed("Integrity check"); SendRconCommand("exit"); return 0; }
    LoadVehicles(); if(!Healthy) { SendRconCommand("exit"); return 0; }
    LoadBases(); if(!Healthy) { SendRconCommand("exit"); return 0; }
    if(!LoadWorldRules() || !LoadClimate() || !LoadFacilities() || !LoadWorldEvent() || !LoadVehicleMods() || !LoadAllCarSecurity() || !LoadAllTuning() || !LoadDistricts(true) || !LoadRadio() || !LoadEvacuation() || !RefreshTraces(true)) {SendRconCommand("exit");return 0;}
    if(!LoadTerrain()) {Healthy=false;SendRconCommand("exit");return 0;}
    LoadCamps();
    if(!LoadCampSecurity()) {FailClosed("Camp security");return 0;}
    LoadCampGates();
    if(!RoadFleet(true)) {FailClosed("Road vehicle initialization");return 0;}
    if(!LoadRoadCaches() || !FieldJobsTick()) {FailClosed("Roadside supplies");return 0;}
    FieldRouteLoad();
    if(!ModTrackLoad()) print("Workshop trial route unavailable: terrain validation failed");
    MarkExpeditions();LoadWastelandLandmarks();LoadArchitecture();
    if(!LivingLoad()) {FailClosed("Living world initialization");return 0;}
    if(!FieldLoadOperations()) {FailClosed("Vehicle operations initialization");return 0;}
    if(!BlackoutLoad()) {FailClosed("Blackout map initialization");return 0;}
    if(!NightLoad()) {FailClosed("Night convoy initialization");return 0;}
    LauncherControlInit();
    SetTimer("HandlingTick",250,true);
    SetTimer("VisualPulse",250,true);
    SetTimer("Tick",1000,true); SetTimer("Checkpoint",15000,true);
    AddPlayerClass(0,2495.0,-1687.0,13.5,0.0,WEAPON_FIST,0,WEAPON_FIST,0,WEAPON_FIST,0);
    if (fexist("migrationcheck.flag") || fexist("v2migrationcheck.flag") || fexist("v3migrationcheck.flag") || fexist("v4migrationcheck.flag")) { MigrationTest(fexist("v2migrationcheck.flag")!=0 || fexist("v3migrationcheck.flag")!=0 || fexist("v4migrationcheck.flag")!=0); SendRconCommand("exit"); return 1; }
    if(fexist("campaignmid.flag")) {CampaignMidPrepare();SendRconCommand("exit");return 1;}
    if(fexist("campaignresume.flag")) {CampaignMidResume();SendRconCommand("exit");return 1;}
    if(fexist("fieldcars.flag")) {FieldCarsFixture();SendRconCommand("exit");return 1;}
    if(fexist("fieldcarsrestart.flag")) {FieldCarsRestart();SendRconCommand("exit");return 1;}
    if(fexist("livingtest.flag")) {LivingTest();SendRconCommand("exit");return 1;}
    if(fexist("livingrestart.flag")) {LivingRestartTest();SendRconCommand("exit");return 1;}
    if(fexist("nightrecover.flag")) {NightRecoverTest();SendRconCommand("exit");return 1;}
    if (fexist("selftest.flag")) { SelfTest(); SendRconCommand("exit"); return 1; }
    if (fexist("restartcheck.flag")) { RestartTest(); SendRconCommand("exit"); return 1; }
    if (fexist("crashcheck.flag")) { CrashProbe(); return 1; }
    print("ZS READY: 10 human players; SQLite WAL/FULL; server authority.");
    return 1;
}
public OnGameModeExit() {
    LivingShutdown();
    CloseTerrain();
    for(new p;p<MAX_PLAYERS;p++) {TerminalClose(p);ClearWasteland(p);HudDestroy(p);if(WVehicle[p]) CancelWorkshop(p);}
    if (Healthy) Checkpoint();
    if (Database) DB_Close(Database);
    return 1;
}
public OnPlayerConnect(playerid) {
    ResetVisualPlayer(playerid);ResetArchitecturePlayer(playerid);
    StreetCancel(playerid);
    BlackoutShaderReset(playerid);
    CampBoundaryReset(playerid);GateHintAfter[playerid]=0;
    FieldDiscoveryNear[playerid]=0;ZAlertAfter[playerid]=0;
    HudProbeClear(playerid);HudEnableAfter[playerid]=0;
    RichInterface[playerid]=false;StreetEffectsReady[playerid]=false;StreetDetailedEffects[playerid]=false;ArchitectureReady[playerid]=false;ArchitectureTour[playerid]=0;GroveLightsReplaced[playerid]=false;
    if (IsPlayerNPC(playerid)) return 1;
    LivingPlayerExit(playerid);TerminalClose(playerid);InteractionReset(playerid);TerminalInputKind[playerid]=0;ClearWasteland(playerid);HudDestroy(playerid);HudNoticeUntil[playerid]=0;ScreamNoticeAfter[playerid]=0;CampSelection[playerid]=-1;
    CommandAt[playerid]=0;MenuRequestAt[playerid]=0;CarJob[playerid]=0;HackUntil[playerid]=0;SaleStable[playerid]=0;WVehicle[playerid]=0;WClone[playerid]=INVALID_VEHICLE_ID;
    ResetTeam(playerid); Role[playerid]=0;RoleAfter[playerid]=0;DownUntil[playerid]=0;
    Generation[playerid]++; RepairTarget[playerid]=0;
    LastVehicle[playerid]=0; Auth[playerid]=false; Spawned[playerid]=false; Attempts[playerid]=0; Search[playerid]=-1; Account[playerid]=0; Joined[playerid]=gettime();
    for(new slot;slot<13;slot++) WeaponPendingUntil[playerid][slot]=0;
    new count;
    for(new p;p<MAX_PLAYERS;p++) if(IsPlayerConnected(p) && !IsPlayerNPC(p)) count++;
    if(count>HUMAN_LIMIT || !Healthy) { Kick(playerid); return 1; }
    TogglePlayerSpectating(playerid,true);
    RussianDialog(playerid,LOGIN_DIALOG,DIALOG_STYLE_PASSWORD,"Вход в мир","Вставь личный токен: Ctrl+V.\nЕсли токена нет, попроси приглашение у хозяина мира.","Войти","Выйти");
    return 1;
}
public OnPlayerDisconnect(playerid, reason) {
    HudProbeClear(playerid);HudEnableAfter[playerid]=0;
    StreetCancel(playerid);
    ResetVisualPlayer(playerid);ResetArchitecturePlayer(playerid);
    LivingPlayerExit(playerid);TerminalClose(playerid);InteractionReset(playerid);TerminalInputKind[playerid]=0;ClearWasteland(playerid);HudDestroy(playerid);
    #pragma unused reason
    CancelWorkshop(playerid);CarJob[playerid]=0;HackUntil[playerid]=0;SaleStable[playerid]=0;
    if (!IsPlayerNPC(playerid) && Auth[playerid] && Healthy) SavePlayer(playerid);
    NightLeave(playerid,false);
    VNavAfter[playerid]=0;ModTrialReset(playerid);
    FieldWorldReset(playerid);
    if(Auth[playerid] && Healthy && LastVehicle[playerid]>0 && VehicleID[LastVehicle[playerid]]) SaveVehicle(LastVehicle[playerid]);
    ResetTeam(playerid);
    LastVehicle[playerid]=0; Auth[playerid]=false; Spawned[playerid]=false; Generation[playerid]++;
    return 1;
}
public OnDialogResponse(playerid,dialogid,response,listitem,inputtext[]) {
    if(TerminalListResponse(playerid,dialogid,response,listitem)) return 1;
    if(TabletRussianResponse(playerid,dialogid,response,listitem)) return 1;
    if(LivingDialog(playerid,dialogid,response,inputtext)) return 1;
    if(TerminalResponse(playerid,dialogid,response,inputtext)) return 1;
    if(CampDialogResponse(playerid,dialogid,response,listitem)) return 1;
    if(HelpDialogResponse(playerid,dialogid,response,listitem)) return 1;
    if(WorkshopResponse(playerid,dialogid,response,listitem,inputtext)) return 1;
    if(dialogid!=LOGIN_DIALOG || Auth[playerid]) return 0;
    if(!response) { Kick(playerid); return 1; }
    if(!Healthy || strlen(inputtext)!=64 || !Login(playerid,inputtext)) {
        Attempts[playerid]++;
        if(Attempts[playerid]>=3) { Kick(playerid); return 1; }
        RussianDialog(playerid,LOGIN_DIALOG,DIALOG_STYLE_PASSWORD,"Не удалось войти","Проверь ник и личный токен из приглашения.","Повторить","Выйти");
        return 1;
    }
    TogglePlayerSpectating(playerid,false);
    SetSpawnInfo(playerid,1,0,PX[playerid],PY[playerid],PZ[playerid],PA[playerid],WEAPON_FIST,0,WEAPON_FIST,0,WEAPON_FIST,0);
    SpawnPlayer(playerid); RussianChat(playerid,COLOR,"Ты в мире выживания. Открой планшет клавишей M.");
    return 1;
}
public OnPlayerRequestSpawn(playerid) { return Auth[playerid]; }
public OnPlayerSpawn(playerid) {
    CampBoundaryReset(playerid);
    if(IsPlayerNPC(playerid)) return 1;
    if(!Auth[playerid]) { TogglePlayerSpectating(playerid,true); return 0; }
    Spawned[playerid]=true; SetPlayerTeam(playerid,FriendlyFire ? NO_TEAM:1);
    TogglePlayerControllable(playerid,DownUntil[playerid]==0);
    SetPlayerPos(playerid,PX[playerid],PY[playerid],PZ[playerid]); SetPlayerFacingAngle(playerid,PA[playerid]);
    SetPlayerInterior(playerid,Inside[playerid]); SetPlayerVirtualWorld(playerid,World[playerid]);
    SetPlayerHealth(playerid,HP[playerid]); SetPlayerArmour(playerid,Armour[playerid]); ResetPlayerMoney(playerid); GivePlayerMoney(playerid,Cash[playerid]);
    ResetPlayerWeapons(playerid);
    new q[128]; format(q,sizeof q,"SELECT slot,weapon,ammo FROM weapons WHERE account_id=%d;",Account[playerid]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    for(new i,n=DB_GetRowCount(r);i<n;i++) { GivePlayerWeapon(playerid,WEAPON:DB_GetFieldInt(r,1),DB_GetFieldInt(r,2));WeaponPendingUntil[playerid][DB_GetFieldInt(r,0)]=GetTickCount()+3000; DB_SelectNextRow(r); }
    DB_FreeResultSet(r);HudCreate(playerid);MarkCamps(playerid);LivingPlayerSpawn(playerid);HudUpdate(playerid);TickWasteland(playerid,true);
    if(!IntroSpawnHint(playerid)) HudNotice(playerid,"M — открыть планшет",10);
    ReplaceGroveLamps(playerid);
    if(!IsPlayerNPC(playerid)) HudProbeBegin(playerid);
    if(DownUntil[playerid]) ApplyAnimation(playerid,"PED","KO_shot_front",4.1,false,false,false,true,0,SYNC_ALL);
    return 1;
}
public OnPlayerEnterCheckpoint(playerid) {return ModTrialEnter(playerid) || AdvanceArchitectureTour(playerid) ? 1:FieldAdvance(playerid);}
public OnPlayerDeath(playerid,killerid,WEAPON:reason) {
    #pragma unused killerid,reason
    if(!Auth[playerid] || !Spawned[playerid] || IsPlayerNPC(playerid)) return 1;
    HudProbeClear(playerid);HudEnableAfter[playerid]=0;
    StreetCancel(playerid);
    LivingPlayerExit(playerid);TerminalClose(playerid);InteractionReset(playerid);TerminalInputKind[playerid]=0;ClearWasteland(playerid);HudDestroy(playerid);CancelWorkshop(playerid);CarJob[playerid]=0;
    new Float:deathX=PX[playerid],Float:deathY=PY[playerid],Float:deathZ=PZ[playerid];
    LivingDeathPosition(playerid,deathX,deathY,deathZ);
    NightLeave(playerid,true);
    ModTrialReset(playerid);
    FieldWaypointClear(playerid);FieldLight[playerid]=false;
    Spawned[playerid]=false; Search[playerid]=-1; RepairTarget[playerid]=0; Bleeding[playerid]=false; Fracture[playerid]=false;
    AssignRandomCamp(playerid); HP[playerid]=100.0; Armour[playerid]=0.0;
    Hunger[playerid]=100.0; Thirst[playerid]=100.0; Infection[playerid]=0.0; Inside[playerid]=0; World[playerid]=0;
    DistrictRespawn(playerid);
    if(DeathConsequences(playerid,true,deathX,deathY,deathZ)) SetTimerEx("Respawn",5000,false,"ii",playerid,Generation[playerid]);
    return 1;
}
forward Respawn(playerid,generation);
public Respawn(playerid,generation) {
    if(Auth[playerid] && generation==Generation[playerid]) {
        SetSpawnInfo(playerid,1,0,PX[playerid],PY[playerid],PZ[playerid],PA[playerid],WEAPON_FIST,0,WEAPON_FIST,0,WEAPON_FIST,0);
        SpawnPlayer(playerid);
    }
    return 1;
}
public OnPlayerTakeDamage(playerid,issuerid,Float:amount,WEAPON:weaponid,bodypart) {
    #pragma unused weaponid,bodypart
    if(!Auth[playerid] || !Spawned[playerid]) return 1;
    if(issuerid!=INVALID_PLAYER_ID && (!FriendlyFire || issuerid==playerid || issuerid<0 || issuerid>=MAX_PLAYERS || !Auth[issuerid])) { SetPlayerHealth(playerid,HP[playerid]); SetPlayerArmour(playerid,Armour[playerid]); return 1; }
    if(amount>0.0 && amount<1000.0) Hurt(playerid,amount,true);
    return 1;
}
public OnPlayerStateChange(playerid,PLAYER_STATE:newstate,PLAYER_STATE:oldstate) {
    if(oldstate==PLAYER_STATE_DRIVER && Auth[playerid] && Healthy && LastVehicle[playerid]>0 && VehicleID[LastVehicle[playerid]]) { SaveVehicle(LastVehicle[playerid]); LastVehicle[playerid]=0; }
    if(newstate==PLAYER_STATE_DRIVER && Auth[playerid]) {
        if(DownUntil[playerid]) {RemovePlayerFromVehicle(playerid);return 1;}
        new v=GetPlayerVehicleID(playerid); LastVehicle[playerid]=v;
        if(VehicleID[v] && (VehicleInWorkshop(v) || !CanDriveCar(playerid,v))) {RemovePlayerFromVehicle(playerid);RussianChat(playerid,BAD,"Нужен ключ или временный доступ после взлома.");}
    }
    return 1;
}
public OnVehicleDeath(vehicleid,killerid) {
    #pragma unused killerid
    if(vehicleid==EvacVehicle && EvacState==2) {EvacTransportLost();return 1;}
    for(new p;p<MAX_PLAYERS;p++) if(WVehicle[p]==vehicleid) CancelWorkshop(p);
    if(VehicleID[vehicleid]) { VDead[vehicleid]=true;ModCrash(vehicleid);FieldTowVehicleGone(vehicleid); VHealth[vehicleid]=0.0; if(SaveVehicle(vehicleid)) SetTimerEx("DestroyDeadCar",100,false,"ii",vehicleid,VehicleID[vehicleid]); }
    return 1;
}

forward DestroyDeadCar(vehicleid,stableid);
public DestroyDeadCar(vehicleid,stableid) {
    if(VehicleID[vehicleid]==stableid && VDead[vehicleid]) {DestroyVehicle(vehicleid);VehicleID[vehicleid]=0;}
    return 1;
}

public OnPlayerUpdate(playerid) {
    if(!CheckCampCrossing(playerid)) return 0;
    if(Auth[playerid] && Spawned[playerid] && GetPlayerState(playerid)==PLAYER_STATE_ONFOOT &&
       (Fracture[playerid] || (NightPhase==NIGHT_HAND && NightCarrier==Account[playerid]))) {
        new Float:x,Float:y,Float:z; GetPlayerVelocity(playerid,x,y,z);
        new Float:horizontal=floatsqroot(x*x+y*y),Float:limit=Fracture[playerid]?0.08:0.14;
        if(horizontal>limit) SetPlayerVelocity(playerid,x*limit/horizontal,y*limit/horizontal,z);
    }
    return 1;
}
