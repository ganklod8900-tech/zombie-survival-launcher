#define MAX_PLAYERS 50
#include <open.mp>
#pragma dynamic 65536
#define HUMAN_LIMIT 10
#define COLOR 0xAADDFFFF
#define BAD 0xFF8888FF
#define ITEMS 12
#define LOGIN_DIALOG 100
new DB:Database;
new bool:Healthy=true;
new bool:Auth[MAX_PLAYERS], bool:Spawned[MAX_PLAYERS];
new Account[MAX_PLAYERS], Revision[MAX_PLAYERS], Attempts[MAX_PLAYERS], Generation[MAX_PLAYERS], Joined[MAX_PLAYERS];
new Float:PX[MAX_PLAYERS],Float:PY[MAX_PLAYERS],Float:PZ[MAX_PLAYERS],Float:PA[MAX_PLAYERS];
new Float:HP[MAX_PLAYERS],Float:Armour[MAX_PLAYERS],Float:Hunger[MAX_PLAYERS],Float:Thirst[MAX_PLAYERS],Float:Infection[MAX_PLAYERS];
new bool:Bleeding[MAX_PLAYERS],bool:Fracture[MAX_PLAYERS];
new WeaponPendingUntil[MAX_PLAYERS][13];
new Cash[MAX_PLAYERS],XP[MAX_PLAYERS][3],Inside[MAX_PLAYERS],World[MAX_PLAYERS];
new Search[MAX_PLAYERS], SearchStarted[MAX_PLAYERS], LastVehicle[MAX_PLAYERS];
new const ItemNames[ITEMS][]={"food","water","medkit","vaccine","fuel","wood","scrap","parts","tools","cloth","bandage","splint"};
#include "modules/storage.inc"
#include "modules/schema.inc"
#include "modules/skills.inc"
#include "modules/crafting.inc"
#include "modules/wounds.inc"
#include "modules/vehicles.inc"
#include "modules/bases.inc"
#include "modules/survival.inc"
#include "modules/commands.inc"
#include "modules/selftest.inc"
main() {}
public OnGameModeInit() {
    SetGameModeText("Zombie Survival Co-op / 10");
    SetServerRule("coop_humans", "0"); SetServerRule("coop_human_limit", "10");
    SetServerRule("coop_npcs", "0"); SetServerRule("coop_version", "0.3.0"); SetServerRule("coop_state", "ready");
    UsePlayerPedAnims(); ManualVehicleEngineAndLights(); DisableInteriorEnterExits(); EnableStuntBonusForAll(false);
    Database=DB_Open("survival.sqlite");
    if (!Database) { print("FATAL: cannot open survival.sqlite"); SendRconCommand("exit"); return 0; }
    if (!SQL("PRAGMA foreign_keys=ON;") || !SQL("PRAGMA journal_mode=WAL;") || !SQL("PRAGMA synchronous=FULL;") || !SQL("PRAGMA busy_timeout=5000;")) return 0;
    new DBResult:r=DB_ExecuteQuery(Database,"PRAGMA user_version;");
    new version=DB_GetFieldInt(r); DB_FreeResultSet(r);
    if(version==1) { print("ZS MIGRATION REQUIRED: use python start.py or manage.py init for a verified v1 backup and migration."); SendRconCommand("exit"); return 0; }
    if (version>2 || !Storage_Migrate()) { FailClosed("Unsupported schema/migration failure"); return 0; }
    for(new i;i<ZCOUNT;i++) Zombie[i]=INVALID_PLAYER_ID;
    new DBResult:check=DB_ExecuteQuery(Database,"PRAGMA integrity_check;");
    new integrity[32]; DB_GetFieldString(check,0,integrity,sizeof integrity); DB_FreeResultSet(check);
    check=DB_ExecuteQuery(Database,"PRAGMA foreign_key_check;"); new broken=DB_GetRowCount(check); DB_FreeResultSet(check);
    if(strcmp(integrity,"ok") || broken) { FailClosed("Integrity check"); SendRconCommand("exit"); return 0; }
    LoadVehicles(); if(!Healthy) { SendRconCommand("exit"); return 0; }
    LoadBases(); if(!Healthy) { SendRconCommand("exit"); return 0; }
    SetTimer("Tick",1000,true); SetTimer("Checkpoint",15000,true);
    AddPlayerClass(0,2495.0,-1687.0,13.5,0.0,WEAPON_FIST,0,WEAPON_FIST,0,WEAPON_FIST,0);
    if (fexist("migrationcheck.flag")) { MigrationTest(); SendRconCommand("exit"); return 1; }
    if (fexist("selftest.flag")) { SelfTest(); SendRconCommand("exit"); return 1; }
    if (fexist("restartcheck.flag")) { RestartTest(); SendRconCommand("exit"); return 1; }
    if (fexist("crashcheck.flag")) { CrashProbe(); return 1; }
    print("ZS READY: 10 human players; SQLite WAL/FULL; server authority.");
    return 1;
}
public OnGameModeExit() {
    if (Healthy) Checkpoint();
    if (Database) DB_Close(Database);
    return 1;
}
public OnPlayerConnect(playerid) {
    if (IsPlayerNPC(playerid)) return 1;
    Generation[playerid]++; RepairTarget[playerid]=0; LastVehicle[playerid]=0; Auth[playerid]=false; Spawned[playerid]=false; Attempts[playerid]=0; Search[playerid]=-1; Account[playerid]=0; Joined[playerid]=gettime();
    for(new slot;slot<13;slot++) WeaponPendingUntil[playerid][slot]=0;
    new count;
    for(new p;p<MAX_PLAYERS;p++) if(IsPlayerConnected(p) && !IsPlayerNPC(p)) count++;
    if(count>HUMAN_LIMIT || !Healthy) { Kick(playerid); return 1; }
    TogglePlayerSpectating(playerid,true);
    ShowPlayerDialog(playerid,LOGIN_DIALOG,DIALOG_STYLE_PASSWORD,"Private co-op login","Enter your personal 64-character token.\nAsk the server owner to create your account first.","Login","Leave");
    return 1;
}
public OnPlayerDisconnect(playerid, reason) {
    #pragma unused reason
    if (!IsPlayerNPC(playerid) && Auth[playerid] && Healthy) SavePlayer(playerid);
    if(Auth[playerid] && Healthy && LastVehicle[playerid]>0 && VehicleID[LastVehicle[playerid]]) SaveVehicle(LastVehicle[playerid]);
    LastVehicle[playerid]=0; Auth[playerid]=false; Spawned[playerid]=false; Generation[playerid]++;
    return 1;
}
public OnDialogResponse(playerid,dialogid,response,listitem,inputtext[]) {
    #pragma unused listitem
    if(dialogid!=LOGIN_DIALOG || Auth[playerid]) return 0;
    if(!response) { Kick(playerid); return 1; }
    if(!Healthy || strlen(inputtext)!=64 || !Login(playerid,inputtext)) {
        Attempts[playerid]++;
        if(Attempts[playerid]>=3) { Kick(playerid); return 1; }
        ShowPlayerDialog(playerid,LOGIN_DIALOG,DIALOG_STYLE_PASSWORD,"Login failed","Check nickname and token. No public registration.","Retry","Leave");
        return 1;
    }
    TogglePlayerSpectating(playerid,false);
    SetSpawnInfo(playerid,1,0,PX[playerid],PY[playerid],PZ[playerid],PA[playerid],WEAPON_FIST,0,WEAPON_FIST,0,WEAPON_FIST,0);
    SpawnPlayer(playerid); SendClientMessage(playerid,COLOR,"Welcome. /help lists server commands. Do not run the single-player MoonLoader pack here.");
    return 1;
}
public OnPlayerRequestSpawn(playerid) { return Auth[playerid]; }
public OnPlayerSpawn(playerid) {
    if(IsPlayerNPC(playerid)) return 1;
    if(!Auth[playerid]) { TogglePlayerSpectating(playerid,true); return 0; }
    Spawned[playerid]=true; SetPlayerTeam(playerid,1);
    SetPlayerPos(playerid,PX[playerid],PY[playerid],PZ[playerid]); SetPlayerFacingAngle(playerid,PA[playerid]);
    SetPlayerInterior(playerid,Inside[playerid]); SetPlayerVirtualWorld(playerid,World[playerid]);
    SetPlayerHealth(playerid,HP[playerid]); SetPlayerArmour(playerid,Armour[playerid]); ResetPlayerMoney(playerid); GivePlayerMoney(playerid,Cash[playerid]);
    ResetPlayerWeapons(playerid);
    new q[128]; format(q,sizeof q,"SELECT slot,weapon,ammo FROM weapons WHERE account_id=%d;",Account[playerid]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    for(new i,n=DB_GetRowCount(r);i<n;i++) { GivePlayerWeapon(playerid,WEAPON:DB_GetFieldInt(r,1),DB_GetFieldInt(r,2)); DB_SelectNextRow(r); }
    DB_FreeResultSet(r); return 1;
}
public OnPlayerDeath(playerid,killerid,WEAPON:reason) {
    #pragma unused killerid,reason
    if(!Auth[playerid] || IsPlayerNPC(playerid)) return 1;
    Spawned[playerid]=false; Search[playerid]=-1; RepairTarget[playerid]=0; Bleeding[playerid]=false; Fracture[playerid]=false;
    PX[playerid]=2495.0; PY[playerid]=-1687.0; PZ[playerid]=13.5; HP[playerid]=100.0; Armour[playerid]=0.0;
    Hunger[playerid]=100.0; Thirst[playerid]=100.0; Infection[playerid]=0.0; Inside[playerid]=0; World[playerid]=0;
    if(SavePlayer(playerid)) SetTimerEx("Respawn",5000,false,"ii",playerid,Generation[playerid]);
    return 1;
}
forward Respawn(playerid,generation);
public Respawn(playerid,generation) { if(Auth[playerid] && generation==Generation[playerid]) SpawnPlayer(playerid); return 1; }
public OnPlayerTakeDamage(playerid,issuerid,Float:amount,WEAPON:weaponid,bodypart) {
    #pragma unused weaponid,bodypart
    if(!Auth[playerid] || !Spawned[playerid]) return 1;
    if(issuerid!=INVALID_PLAYER_ID) { SetPlayerHealth(playerid,HP[playerid]); SetPlayerArmour(playerid,Armour[playerid]); return 1; }
    if(amount>0.0 && amount<1000.0) Hurt(playerid,amount,true);
    return 1;
}
public OnPlayerStateChange(playerid,PLAYER_STATE:newstate,PLAYER_STATE:oldstate) {
    if(oldstate==PLAYER_STATE_DRIVER && Auth[playerid] && Healthy && LastVehicle[playerid]>0 && VehicleID[LastVehicle[playerid]]) { SaveVehicle(LastVehicle[playerid]); LastVehicle[playerid]=0; }
    if(newstate==PLAYER_STATE_DRIVER && Auth[playerid]) {
        new v=GetPlayerVehicleID(playerid); LastVehicle[playerid]=v;
        if(VehicleID[v] && VLocked[v] && VOwner[v]!=Account[playerid]) RemovePlayerFromVehicle(playerid);
    }
    return 1;
}
public OnVehicleDeath(vehicleid,killerid) {
    #pragma unused killerid
    if(VehicleID[vehicleid]) { VDead[vehicleid]=true; VHealth[vehicleid]=0.0; if(SaveVehicle(vehicleid)) SetTimerEx("DestroyDeadCar",100,false,"ii",vehicleid,VehicleID[vehicleid]); }
    return 1;
}

forward DestroyDeadCar(vehicleid,stableid);
public DestroyDeadCar(vehicleid,stableid) { if(VehicleID[vehicleid]==stableid && VDead[vehicleid]) DestroyVehicle(vehicleid); return 1; }

public OnPlayerUpdate(playerid) {
    if(Auth[playerid] && Spawned[playerid] && Fracture[playerid] && GetPlayerState(playerid)==PLAYER_STATE_ONFOOT) {
        new Float:x,Float:y,Float:z; GetPlayerVelocity(playerid,x,y,z);
        new Float:horizontal=floatsqroot(x*x+y*y);
        if(horizontal>0.08) SetPlayerVelocity(playerid,x*0.08/horizontal,y*0.08/horizontal,z);
    }
    return 1;
}
