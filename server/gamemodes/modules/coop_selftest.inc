stock CoopSelfTest() {
    new p=MAX_PLAYERS-4,peer=MAX_PLAYERS-5,q[450];TestCharacter(p,"__coop");TestCharacter(peer,"__rescued");
    Test(GetVehicleSeats(413)==3,"passenger seat limit uses vehicle model, not runtime ID");
    format(q,sizeof q,"INSERT INTO weapons VALUES(%d,2,22,2);",Account[p]);SQL(q);
    Test(SpendFirearmRound(p,WEAPON_COLT45) && SpendFirearmRound(p,WEAPON_COLT45) && !SpendFirearmRound(p,WEAPON_COLT45),"accepted firearm shots debit exactly once and stop at zero");
    Test(SelectRole(p,1,false) && !SelectRole(p,2,false),"role choice durable with cooldown");
    LoadCharacter(p);Test(Role[p]==1 && RoleAfter[p]>gettime(),"medic role survives reload");
    format(q,sizeof q,"INSERT INTO inventory VALUES(%d,2,2),(%d,10,1);",Account[p],Account[p]);SQL(q);
    Test(KnockDown(peer),"downed timer saved immediately");LoadCharacter(peer);Test(DownUntil[peer]>gettime() && HP[peer]==10.0,"downed state cannot reset on reload");
    new before=Revision[peer];
    Test(AidApply(p,peer,0,false) && HP[peer]==50.0 && !DownUntil[peer] && Revision[peer]==before+1 && ItemQty(p,2)==1,"medic revive commits both players and one medkit");
    Test(!AidApply(p,peer,0,false) && ItemQty(p,2)==1,"repeat revive cannot spend or reward twice");
    Bleeding[peer]=true;Test(AidApply(p,peer,1,false) && !Bleeding[peer] && ItemQty(p,10)==0,"teammate bandage atomically heals bleeding");
    Test(!AidApply(p,p,0,false) && !AidApply(p,peer,0,true),"self aid and remote unauthenticated geometry rejected");
    format(q,sizeof q,"INSERT INTO inventory VALUES(%d,5,6),(%d,6,4),(%d,1,1);",Account[p],Account[p],Account[p]);SQL(q);
    Test(FacilityBuild(p,1,1) && !FacilityBuild(p,1,1),"shared garden built only once");
    Test(FacilityTend(p,1) && !FacilityTend(p,1),"one watering cannot be duplicated");
    SQL("UPDATE facilities SET ready_at=1 WHERE base_id=1 AND kind=1;");TickFacilities();
    Test(FacilityHarvest(p,1,1) && ItemQty(p,0)==4 && !FacilityHarvest(p,1,1),"garden harvest yields exactly four food once");
    Test(FacilityBuild(p,1,0),"rain collector construction");
    SQL("UPDATE facilities SET ready_at=1 WHERE base_id=1 AND kind=0;");new weather=GetWeather();SetWeather(8);TickFacilities();SetWeather(weather);
    Test(FacilityHarvest(p,1,0) && ItemQty(p,1)==1 && !FacilityHarvest(p,1,0),"rain collector yields once under wet weather");
    Test(AdvanceWorldEvent(gettime()) && EventKind==0,"first scheduled helicopter event");
    Test(ClaimWorldEvent(p,false) && !ClaimWorldEvent(peer,false),"global event reward cannot be claimed by two players");
    Test(Scalar("SELECT count(*) FROM event_claims;")==1 && Cash[p]==600,"one durable event receipt and cash reward");
    LoadWorldEvent();Test(EventClaim==Account[p] && !ClaimWorldEvent(p,false),"claimed event stays claimed after reload");
    Test(!AdvanceWorldEvent(gettime()),"event schedule cannot be forced early");
    format(q,sizeof q,"INSERT OR REPLACE INTO inventory VALUES(%d,5,3),(%d,6,2),(%d,7,3),(%d,8,1);",Account[p],Account[p],Account[p],Account[p]);SQL(q);
    Test(FacilityBuild(p,1,2) && ItemQty(p,8)==1,"workbench consumes parts and retains tools");
    SQL("UPDATE bases SET generator=1,power=1,fuel=10 WHERE id=1;");RefreshGenerators();
    for(new kind=1;kind<4;kind++) {
        SQL("UPDATE world_event SET ends_at=0,next_at=0 WHERE id=1;");
        Test(AdvanceWorldEvent(gettime()) && EventKind==kind,"scheduled event rotates to next type");
        if(kind==3) Test(GridOff && LampObject[0]==INVALID_OBJECT_ID,"power failure switches off shelter lights");
        Test(ClaimWorldEvent(p,false) && !ClaimWorldEvent(peer,false),"each event type has exactly one successful claim");
    }
    Test(!GridOff && LampObject[0]!=INVALID_OBJECT_ID && Scalar("SELECT count(*) FROM event_claims;")==4,"repair restores power and all event receipts remain durable");
    EmitNoise(42,1000.0,1000.0,20.0,100.0,30);Test(HeardNoise(1010.0,1000.0,20.0)>=0 && HeardNoise(1500.0,1000.0,20.0)==-1,"noise has bounded hearing radius");
    for(new i;i<NOISE_SLOTS;i++) NoiseUntil[i]=0;
    Test(HeardNoise(1010.0,1000.0,20.0)==-1,"expired lure cannot attract zombies");
    Test(!Grant(p,-1,1) && !Spend(p,0,-1),"negative inventory mutation rejected");
    new deaths=DeathBag;DeathBag=1;HP[peer]=100.0;
    Test(DeathConsequences(peer) && Cash[peer]==450 && BagSize(peer)==0,"configured death cash and bag penalty persists");DeathBag=deaths;
    Test(SelectRole(peer,3,false),"scout role selection");
    Test(KnockDown(peer) && SavePlayer(p),"coop state final checkpoint");
    format(q,sizeof q,"SELECT count(*) FROM events WHERE action='team_aid' AND payload LIKE 'target=%d;%%';",Account[peer]);Test(Scalar(q)==2,"aid audit identifies recipient");
    ClimateDue=gettime()-1;Test(TickClimate() && ClimateStep==1 && ClimateDue>gettime(),"weather cycle and next transition are saved");
    HordeSelfTest();
    Auth[p]=false;Auth[peer]=false;
}
stock CoopRestartTest() {
    new p=MAX_PLAYERS-4,peer=MAX_PLAYERS-5;
    Account[p]=Scalar("SELECT id FROM accounts WHERE name='__coop';");Account[peer]=Scalar("SELECT id FROM accounts WHERE name='__rescued';");
    Test(LoadCharacter(p) && LoadCharacter(peer) && Role[p]==1 && Role[peer]==3,"roles preserved across real process restart");
    Test(DownUntil[peer]>0 && Cash[peer]==450 && HP[peer]==10.0,"downed deadline and death penalty preserved across restart");
    Test(Scalar("SELECT count(*) FROM event_claims;")==4 && EventClaim==Account[p],"event receipt preserved across process restart");
    Test(Scalar("SELECT count(*) FROM facilities WHERE base_id=1;")==3,"facilities preserved across process restart");
    Test(ClimateStep==1 && ClimateDue>0,"weather state survives process restart");
}

stock HordeSelfTest() {
    new proxy=NPC_Create("ZS_HordeProbe");Test(NPC_IsValid(proxy),"horde probe NPC creation");if(!NPC_IsValid(proxy)) return 0;
    NPC_Spawn(proxy);NPC_SetPos(proxy,1500.0,-1400.0,13.5);Auth[proxy]=true;Spawned[proxy]=true;DownUntil[proxy]=0;
    new limit=ZombieLimit,seconds=Seconds;ZombieLimit=3;Seconds=3;
    EmitNoise(42,1500.0,-1400.0,13.5,170.0,30);TickHordes();TickHordes();
    new count,attracted;for(new i;i<ZCOUNT;i++) if(NPC_IsValid(Zombie[i])) {count++;if(ZTarget[i]==-2) attracted++;}
    Test(count==3 && attracted==3,"native noise burst respects NPC cap and targets sound");
    for(new s;s<ZCOUNT;s++) if(NPC_IsValid(Zombie[s])) {
        new z=Zombie[s],serial;
        NPC_SetPos(z,1500.5,-1400.0,13.5);
        NPC_SetHealth(proxy,100.0);HP[proxy]=100.0;Armour[proxy]=0.0;
        Test(StartInfectedSwing(s,proxy)==1,"infected winds up before scripted damage");
        serial=ZSwingSerial[s];
        OnNPCTakeDamage(z,proxy,6.0,WEAPON_FIST,3);
        LandInfectedSwing(s,z,serial,proxy,Generation[proxy]);
        Test(!InfectedCanAct(s) && !NPC_IsMeleeAttacking(z) && !StartInfectedSwing(s,proxy) && HP[proxy]==100.0,
            "a real NPC stagger cancels queued melee damage and blocks new swings");
        Test(!OnNPCGiveDamage(z,proxy,9.0,WEAPON_FIST,3) && HP[proxy]==100.0,"late native melee reports cannot damage a stunned player target");
        ZStunnedUntil[s]=GetTickCount()-1;
        Test(InfectedCanAct(s) && StartInfectedSwing(s,proxy),"infected can attack again when stagger expires");
        LandInfectedSwing(s,z,ZSwingSerial[s],proxy,Generation[proxy]);
        Test(HP[proxy]<100.0,"a completed swing still deals scripted damage");
        break;
    }
    for(new i;i<ZCOUNT;i++) if(NPC_IsValid(Zombie[i])) {NPC_Destroy(Zombie[i]);Zombie[i]=INVALID_PLAYER_ID;}
    Auth[proxy]=false;Spawned[proxy]=false;NPC_Destroy(proxy);ZombieLimit=limit;Seconds=seconds;for(new i;i<NOISE_SLOTS;i++) NoiseUntil[i]=0;return 1;
}
