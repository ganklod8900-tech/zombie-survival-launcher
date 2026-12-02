new Zombie[ZCOUNT],ZTarget[ZCOUNT],ZCreated[ZCOUNT];
new bool:ZCredited[ZCOUNT];
new Seconds;
stock Hurt(playerid,Float:amount,bool:physical=false) {
    if(DownUntil[playerid]) return 0;
    if(physical && (IsCampProtected(playerid) || SpawnShieldUntil[playerid]>gettime())) return 0;
    LWRaidSearch[playerid]=-1;EditorCancel(playerid);
    CarJob[playerid]=0;
    AidTarget[playerid]=INVALID_PLAYER_ID;DropCarried(playerid);
    Search[playerid]=-1; RepairTarget[playerid]=0;
    if(physical && Armour[playerid]>0.0) { new Float:used=amount<Armour[playerid] ? amount:Armour[playerid]; Armour[playerid]-=used; amount-=used; }
    HP[playerid]-=amount; if(HP[playerid]<0.0) HP[playerid]=0.0;
    if(physical && HP[playerid]<=0.0) {KnockDown(playerid);return 1;}
    if(physical) ApplyInjury(playerid,amount);
    SetPlayerArmour(playerid,Armour[playerid]); SetPlayerHealth(playerid,HP[playerid]);return 1;
}
stock bool:Consume(playerid,item) {
    if(item!=0 && item!=1 && item!=2 && item!=3 && item!=10 && item!=11) return false;
    new Float:hp=HP[playerid],Float:h=Hunger[playerid],Float:t=Thirst[playerid],Float:infection=Infection[playerid];
    new bool:bleed=Bleeding[playerid],bool:fracture=Fracture[playerid],award;
    switch(item) {
        case 0: { if(h>=100.0) return false; h+=45.0; if(h>100.0) h=100.0; }
        case 1: { if(t>=100.0) return false; t+=55.0; if(t>100.0) t=100.0; }
        case 2: { if(hp>=100.0) return false; hp+=25.0+3.0*LivingRank(playerid,0)+5.0*SkillLevel(playerid,2)+(Role[playerid]==1 ? 10.0:0.0); if(hp>100.0) hp=100.0; award=8; }
        case 3: { if(infection<=0.0) return false; infection=0.0; award=10; }
        case 10: { if(!bleed) return false; bleed=false; hp+=5.0+SkillLevel(playerid,2); if(hp>100.0) hp=100.0; award=5; }
        case 11: { if(!fracture) return false; fracture=false; award=5; }
    }
    if(!BeginPlayer(playerid)) return false;
    if(!Spend(playerid,item,1)) return Rollback();
    new q[400]; format(q,sizeof q,"UPDATE characters SET health=%.3f,hunger=%.5f,thirst=%.5f,infection=%.5f WHERE account_id=%d;",hp,h,t,infection,Account[playerid]);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE character_wounds SET bleeding=%d,fracture=%d WHERE account_id=%d;",_:bleed,_:fracture,Account[playerid]);
    if(!SQL(q) || (award>0 && !StageXP(playerid,2,award)) || !CommitPlayer(playerid,"use_item")) return Rollback();
    HP[playerid]=hp; Hunger[playerid]=h; Thirst[playerid]=t; Infection[playerid]=infection;
    Bleeding[playerid]=bleed; Fracture[playerid]=fracture;
    if(award>0) AcceptXP(playerid,2,award);
    if(Spawned[playerid]) SetPlayerHealth(playerid,hp); return true;
}
stock bool:Loot(playerid,site) {
    if(site<0 || site>=10 || !BeginPlayer(playerid)) return false;
    new q[300]; format(q,sizeof q,"INSERT OR IGNORE INTO world_loot(site_id,available_at) VALUES(%d,0);",site);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE world_loot SET available_at=CAST((julianday('now')-2440587.5)*86400 AS INTEGER)+%d WHERE site_id=%d AND available_at<=CAST((julianday('now')-2440587.5)*86400 AS INTEGER);",LootSeconds,site);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    new item=SiteItems[site];
    if(!Grant(playerid,item,2)) return Rollback();
    format(q,sizeof q,"UPDATE characters SET cash=cash+50,survival=MIN(500,survival+10) WHERE account_id=%d;",Account[playerid]);
    if(!SQL(q) || !StageLootTrace(playerid,site) || !CommitPlayer(playerid,"loot")) return Rollback();
    TracesDirty=true;
    Cash[playerid]+=50; XP[playerid][0]+=10; if(XP[playerid][0]>500) XP[playerid][0]=500; GivePlayerMoney(playerid,50); return true;
}
stock ClosestHuman(Float:x,Float:y,Float:z,Float:range) {
    new best=INVALID_PLAYER_ID; new Float:nearest=range*range;
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && !DownUntil[p] && SpawnShieldUntil[p]<=gettime() && !IsCampProtected(p) && GetPlayerInterior(p)==0 && GetPlayerVirtualWorld(p)==0) {
        new Float:a,Float:b,Float:c; GetPlayerPos(p,a,b,c); new Float:d=(a-x)*(a-x)+(b-y)*(b-y)+(c-z)*(c-z);
        if(d<nearest) { nearest=d; best=p; }
    }
    return best;
}
forward Tick();
public Tick() {
    new queryHumans, queryBots;
    for(new p;p<MAX_PLAYERS;p++) if(IsPlayerConnected(p)) { if(IsPlayerNPC(p)) queryBots++; else queryHumans++; }
    SetServerRule("coop_humans", "%d", queryHumans); SetServerRule("coop_npcs", "%d", queryBots);
    if(!Healthy) return 1;
    Seconds++;
    new hour=BlackoutHour();if(GetWorldTime()!=hour) SetWorldTime(hour);
    for(new p;p<MAX_PLAYERS;p++) {
        if(IsPlayerConnected(p) && !IsPlayerNPC(p) && !Auth[p] && gettime()-Joined[p]>60) Kick(p);
        if(!Auth[p] || !Spawned[p]) continue;
        HudProbeTick(p);
        if(WVehicle[p]) {StreetCancel(p);continue;}
        Capture(p);
        StreetTick(p);
        NightTickPlayer(p);
        InfectedFootsteps(p);
        RaidSearchTick(p);
        TickCarJob(p);
        if(!TickTeam(p)) continue;
        TickRepair(p);
        new Float:needRate=NeedsRate(p);
        Hunger[p]-=100.0*needRate/2400.0; Thirst[p]-=100.0*needRate/1500.0;
        if(Hunger[p]<0.0) Hunger[p]=0.0; if(Thirst[p]<0.0) Thirst[p]=0.0;
        if(Hunger[p]<=0.0 || Thirst[p]<=0.0) Hurt(p,2.0);
        if(Infection[p]>0.0) { Infection[p]+=100.0/900.0; if(Infection[p]>100.0) Infection[p]=100.0; if(Infection[p]>=100.0) Hurt(p,2.0); }
        if(Bleeding[p] && Seconds%5==0) Hurt(p,1.0);
        HudUpdate(p);
        if(Seconds%3==0) {
            TickWasteland(p);FieldDiscoverNearby(p);FieldObserve(p);FieldObserveOwned(p);ModTrialTick(p);FieldRouteCheck(p);FieldLocalWeather(p);
            if(!RichInterface[p] && !IsPlayerNPC(p) && !IsTerminalOpen(p)) InteractionHint(p);
        }
        if(Search[p]>=0) {
            new site=Search[p];
            if(GetPlayerState(p)!=PLAYER_STATE_ONFOOT || GetPlayerInterior(p)!=0 || GetPlayerVirtualWorld(p)!=0 || !IsPlayerInRangeOfPoint(p,6.0,Sites[site][0],Sites[site][1],Sites[site][2])) { Search[p]=-1; continue; }
            if(gettime()-SearchStarted[p]>=(Role[p]==3 ? 3:5)) { Search[p]=-1; RussianChat(p,COLOR,Loot(p,site) ? "Припасы собраны. Получено $50.":"Припасы ещё не появились, рюкзак полон или сохранение недоступно."); }
        }
        if(GetPlayerState(p)==PLAYER_STATE_DRIVER) {
            new v=GetPlayerVehicleID(p);
            if(VehicleID[v] && !VDead[v]) {
                new engine,lights,alarm,doors,bonnet,boot,objective; GetVehicleParamsEx(v,engine,lights,alarm,doors,bonnet,boot,objective);
                if(!CanDriveCar(p,v)) {SetVehicleParamsEx(v,0,lights,alarm,doors,bonnet,boot,objective);RemovePlayerFromVehicle(p);continue;}
                if(engine==1) {
                    VFuel[v]-=100.0/2100.0*TuneFuelRate(v); VBattery[v]-=0.025*ModBatteryRate(v); VEngine[v]-=(VMods[v][1] ? 0.003:0.01)*(1.0+0.1*VTune[v][3]);
                    if(VFuel[v]<0.0) VFuel[v]=0.0; if(VBattery[v]<0.0) VBattery[v]=0.0; if(VEngine[v]<0.0) VEngine[v]=0.0;
                    if(VFuel[v]<=0.0 || VBattery[v]<=0.0 || VEngine[v]<=0.0) SetVehicleParamsEx(v,0,lights,alarm,doors,bonnet,boot,objective);
                }
            }
        }
    }
    BlackoutVehicleTick();VisualTick();TickNoise();TickHordes();TickCampGates();InfectedBodyTick();FieldTowTick();
    if(Seconds%15==0 && (!RoadFleet() || !FieldJobsTick())) {FailClosed("Roads and field jobs update");return 1;}
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p]) for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && !VDead[v] && IsVehicleStreamedIn(v,p)) SetVehicleParamsForPlayer(v,p,0,VLocked[v] && !HasCarKey(p,v) && !FieldHasRole(p,v,FIELD_DRIVE));
    if(Seconds%5==0) {LivingTick(5);TickClimate();TickFacilities();TickWorldEvents();TickDistricts(gettime());AdvanceRadio(gettime());TickEvacuation();TickTraces(Seconds);}
    if(Seconds%5==0 && !BlackoutFuelTick()) {FailClosed("Blackout fuel tick");return 1;}
    return 1;
}
forward Checkpoint();
public Checkpoint() {
    if(!Healthy) return 0;
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && !WVehicle[p]) if(!SavePlayer(p)) return 0;
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && (VDead[v] || IsValidVehicle(v)) && !VehicleInWorkshop(v)) if(!SaveVehicle(v)) return 0;
    return 1;
}
public OnNPCDeath(npcid,killerid,WEAPON:reason) {
    #pragma unused reason
    new slot=-1;for(new i;i<ZCOUNT;i++) if(Zombie[i]==npcid && !ZCredited[i]) {slot=i;break;}
    if(slot<0) return 1;ZCredited[slot]=true;
    new Float:x,Float:y,Float:z;NPC_GetPos(npcid,x,y,z);if(ZDomain[slot]==2)RaidGuardSave(slot);else if(ZDomain[slot]==1)HordeKilled(slot);DistrictKill(x,y,z);
    if(killerid>=0 && killerid<MAX_PLAYERS && Auth[killerid]) {
        if(BeginPlayer(killerid)) { if(StageXP(killerid,0,5) && CommitPlayer(killerid,"zombie_kill")) AcceptXP(killerid,0,5); else Rollback(); }
        if(ZDomain[slot]!=2) InfectedBodyDrop(ZKind[slot],x,y,z);
    }
    return 1;
}

stock bool:Buy(playerid,item) {
    new prices[ITEMS]={25,10,50,120,40,15,25,60,150,10,20,30};
    if(item<0 || item>=ITEMS || Cash[playerid]<prices[item] || !BeginPlayer(playerid)) return false;
    if(!Grant(playerid,item,1)) return Rollback();
    new q[240]; format(q,sizeof q,"UPDATE characters SET cash=cash-%d WHERE account_id=%d AND cash>=%d;",prices[item],Account[playerid],prices[item]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !CommitPlayer(playerid,"buy")) return Rollback();
    Cash[playerid]-=prices[item]; GivePlayerMoney(playerid,-prices[item]); return true;
}
