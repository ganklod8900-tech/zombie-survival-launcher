stock CampaignSeed(playerid,item,qty) {
    new q[250];format(q,sizeof q,"INSERT OR REPLACE INTO inventory VALUES(%d,%d,%d);",Account[playerid],item,qty);return SQL(q);
}
stock CampaignTest() {
    new p=MAX_PLAYERS-6,peer=MAX_PLAYERS-7,q[450];TestCharacter(p,"__campaign");TestCharacter(peer,"__partner");
    DistrictKill(DistrictPos[0][0],DistrictPos[0][1],DistrictPos[0][2]);DistrictKill(DistrictPos[0][0],DistrictPos[0][1],DistrictPos[0][2]);DistrictKill(DistrictPos[0][0],DistrictPos[0][1],DistrictPos[0][2]);
    CampaignSeed(p,7,2);CampaignSeed(p,4,1);CampaignSeed(p,6,2);
    Test(DistrictAction(p,0,"claim",false) && !DistrictAction(peer,0,"claim",false),"district capture consumes resources once");
    Test(DistrictAction(p,0,"home",false),"captured district can become persistent home");
    TickDistricts(gettime()+300);CampaignSeed(p,5,2);CampaignSeed(p,6,1);
    Test(DistrictDefense[0]==90 && DistrictAction(p,0,"defend",false) && DistrictDefense[0]==100,"district defense decays and repairs");
    Test(AdvanceRadio(gettime()) && RadioKind==2,"first radio job repairs relay");
    CampaignSeed(p,7,2);CampaignSeed(p,6,2);
    Test(RadioAction(p,"repair",false) && !RadioAction(peer,"repair",false),"relay job completed once");
    Test(Scalar("SELECT CAST(value AS INTEGER) FROM world_state WHERE key='relay_until';")>gettime(),"relay unlock persists for evacuation");
    SQL("UPDATE radio_job SET deadline=0,next_at=0;");LoadRadio();Test(AdvanceRadio(gettime()) && RadioKind==0,"radio rotates to missing group");
    Test(RadioAction(p,"search",false) && !RadioAction(peer,"search",false),"missing group search is shared and cannot repeat");
    CampaignSeed(peer,0,1);CampaignSeed(peer,1,1);Test(RadioAction(peer,"return",false),"another teammate may return the group report");
    SQL("UPDATE radio_job SET deadline=0,next_at=0;");LoadRadio();Test(AdvanceRadio(gettime()) && RadioKind==1,"radio rotates to medicine delivery");
    CampaignSeed(peer,2,2);Test(RadioAction(peer,"deliver",false) && !RadioAction(p,"deliver",false),"medicine delivery rewards once");
    new v=1;while(v<MAX_VEHICLES && !VehicleID[v]) v++;Test(v<MAX_VEHICLES,"campaign car exists");
    if(v<MAX_VEHICLES) {
        format(q,sizeof q,"UPDATE vehicles SET owner_id=%d WHERE id=%d;",Account[p],VehicleID[v]);SQL(q);VOwner[v]=Account[p];
        CampaignSeed(p,8,1);CampaignSeed(p,5,3);CampaignSeed(p,6,4);
        Test(UpgradeCar(p,v,0,false) && VehicleCapacity(v)==Capacity(VModel[v])+20 && !UpgradeCar(p,v,0,false),"rack adds twenty slots only once");
        CampaignSeed(p,7,3);CampaignSeed(p,6,3);Test(UpgradeCar(p,v,1,false),"radiator upgrade saved");
        CampaignSeed(p,7,2);CampaignSeed(p,6,2);CampaignSeed(p,9,2);Test(UpgradeCar(p,v,2,false),"muffler upgrade saved");
        CampaignSeed(p,7,2);CampaignSeed(p,6,1);Test(BatteryCraft(p,false) && BatteryCount(p)==1,"portable battery crafted once");
        VBattery[v]=17.0;Test(BatteryCar(p,v,false,false) && VBattery[v]==100.0,"battery swap installs charged pack");
        Test(!BatteryCar(p,v,false,false),"repeated battery install cannot create charge");
        Test(BatteryCar(p,v,true,false) && VBattery[v]==0.0 && BatteryCount(p)==2 && !BatteryCar(p,v,true,false),"battery removal preserves charge and cannot repeat");
    }
    CampaignSeed(p,4,0);Test(!BatteryCharge(p,false),"charging without fuel rolls back");CampaignSeed(p,4,1);Test(BatteryCharge(p,false) && !BatteryCharge(p,false),"one charge operation spends fuel and stops at full");
    Test(DropBag(p,false) && BagSize(p)==0,"dropped backpack contains resources and battery packs");
    new bag=Scalar("SELECT max(id) FROM world_traces WHERE kind=0;");
    Test(TakeTrace(p,bag,false) && !TakeTrace(peer,bag,false) && BatteryCount(p)==2,"backpack claimed once without duplicating batteries");
    CampaignSeed(p,4,6);CampaignSeed(p,7,6);CampaignSeed(p,2,4);
    Test(EvacDonate(p,4,6,false) && EvacDonate(p,7,6,false) && EvacDonate(p,2,4,false),"team evacuation supply pool committed");
    Test(!EvacDonate(peer,4,1,false) && EvacCall(p,false) && !EvacCall(peer,false),"evac supply cap and call are one-time");
    Test(EvacJoin(peer,false) && !EvacJoin(peer,false),"evac participant registration idempotent");
    AdvanceEvacuation(gettime(),false);Test(EvacProgress==0,"empty evacuation zone never gains offline progress");
    for(new i;i<24;i++) AdvanceEvacuation(gettime(),true);
    Test(EvacState==2 && EvacProgress==120 && EvacVehicle!=INVALID_VEHICLE_ID,"holding zone summons actual transport vehicle");
    new cash=Cash[p];Test(EvacBoard(p,false) && Cash[p]==cash+500 && !EvacBoard(p,false),"evac reward and extraction are exactly once");
    Test(EvacBoard(peer,false),"second registered teammate can evacuate");
    AdvanceEvacuation(gettime()+121,false);Test(EvacState==3 && EvacVehicle==INVALID_VEHICLE_ID,"successful evacuation ends with persistent cooldown");
    Test(InfectedHP(3)>InfectedHP(0) && InfectedMove(2)==NPC_MOVE_TYPE_SPRINT && InfectedHit(3)>InfectedHit(0),"special infected have different health, movement and damage");
    ZKind[7]=1;ZScreamAfter[7]=0;ZScreamWindup[7]=0;
    Test(!ScreamInfected(7,p,1400.0,-1400.0,13.5) && ZScreamWindup[7]>gettime(),"screamer gives players time to break contact");
    ScreamInfected(7,INVALID_PLAYER_ID,1400.0,-1400.0,13.5);
    Test(ZScreamWindup[7]==0,"losing contact cancels the scream");
    ZScreamWindup[7]=gettime()-1;
    Test(ScreamInfected(7,p,1400.0,-1400.0,13.5) && !ScreamInfected(7,p,1400.0,-1400.0,13.5),"screamer calls noise once per cooldown");
    new npc=NPC_Create("ZS_SpecialProbe");Test(NPC_IsValid(npc),"special infected native probe");if(NPC_IsValid(npc)) {NPC_Spawn(npc);NPC_SetHealth(npc,InfectedHP(3));Test(NPC_GetHealth(npc)==InfectedHP(3),"heavy infected native health applied");NPC_SetPos(npc,1400,-1400,13.5);Test(NPC_Move(npc,1410,-1400,13.5,InfectedMove(2)) && NPC_IsMoving(npc),"runner uses native sprint movement");NPC_Destroy(npc);}
    new lossRule=DeathBag;DeathBag=1;
    Test(DeathConsequences(peer,true,1200.0,-1500.0,13.5) && BagSize(peer)==0,"death creates recoverable backpack and memorial atomically");DeathBag=lossRule;
    format(q,sizeof q,"SELECT count(*) FROM world_traces WHERE kind=2 AND owner_id=%d AND x=1200 AND y=-1500;",Account[peer]);Test(Scalar(q)==1,"memorial uses death position rather than respawn position");
    Test(SavePlayer(p) && SavePlayer(peer),"campaign player checkpoints");Auth[p]=false;Auth[peer]=false;
}
stock CampaignRestartTest() {
    new p=MAX_PLAYERS-6;Account[p]=Scalar("SELECT id FROM accounts WHERE name='__campaign';");Test(LoadCharacter(p),"campaign account loads after restart");
    Test(DistrictPower[0]==1 && DistrictDefense[0]==100,"district control survives restart");
    Test(Scalar("SELECT count(*) FROM radio_claims;")==3 && RadioPhase==2,"radio progression survives restart");
    Test(EvacState==3 && Scalar("SELECT count(*) FROM evac_members WHERE rewarded=1;")==2,"evacuated members cannot collect reward again after restart");
    Test(BatteryCount(p)==2,"battery charges survive restart");
    new q[220];format(q,sizeof q,"SELECT CAST(sum(charge) AS INTEGER) FROM battery_packs WHERE account_id=%d;",Account[p]);Test(Scalar(q)==200,"battery energy remains exact after restart");Test(VMods[1][0] && VMods[1][1] && VMods[1][2],"all vehicle modifications survive restart");
    Test(Scalar("SELECT count(*) FROM world_traces WHERE kind=0 AND owner_id=(SELECT id FROM accounts WHERE name='__campaign') AND claimed_by IS NOT NULL;")==1,"claimed backpack remains claimed after restart");
}
stock CampaignMidPrepare() {
    new q[450];Test(SQL("BEGIN IMMEDIATE;"),"midpoint begin");
    format(q,sizeof q,"UPDATE evacuation SET cycle=cycle+1,state=1,progress=60,deadline=%d,reset_at=0 WHERE id=1;",gettime()+600);SQL(q);
    SQL("INSERT INTO evac_members(cycle,account_id) SELECT cycle,(SELECT id FROM accounts WHERE name='__campaign') FROM evacuation;");
    format(q,sizeof q,"UPDATE radio_job SET sequence=sequence+1,kind=0,phase=1,deadline=%d,next_at=%d,claimed_by=NULL WHERE id=1;",gettime()+600,gettime()+1800);SQL(q);
    format(q,sizeof q,"UPDATE world_event SET sequence=sequence+1,kind=1,ends_at=%d,next_at=%d,claimed_by=NULL WHERE id=1;",gettime()+300,gettime()+1200);SQL(q);Test(SQL("COMMIT;"),"midpoint committed");
    printf("MIDPOINT PREPARED healthy=%d",_:Healthy);
}
stock CampaignMidResume() {
    new p=MAX_PLAYERS-6;Account[p]=Scalar("SELECT id FROM accounts WHERE name='__campaign';");Auth[p]=true;Spawned[p]=false;Test(LoadCharacter(p),"midpoint character reload");
    Test(EvacState==1 && EvacProgress==60 && RadioKind==0 && RadioPhase==1 && EventKind==1 && !EventClaim,"active missions survive a genuine process restart");
    AdvanceEvacuation(gettime(),false);Test(EvacProgress==60,"restart or empty area cannot finish the defense timer");
    for(new i;i<12;i++) AdvanceEvacuation(gettime(),true);Test(EvacState==2,"remaining defense time resumes after restart");
    Test(EvacBoard(p,false) && !EvacBoard(p,false),"resumed extraction reward stays one-time");
    CampaignSeed(p,0,1);CampaignSeed(p,1,1);Test(RadioAction(p,"return",false) && !RadioAction(p,"return",false),"resumed group report completed once");
    Test(ClaimWorldEvent(p,false) && !ClaimWorldEvent(p,false),"resumed survivor event completed once");Auth[p]=false;
    printf("MIDPOINT RESUMED healthy=%d",_:Healthy);
}
