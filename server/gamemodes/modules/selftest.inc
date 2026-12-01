stock Test(bool:condition,const label[]) {
    if(!condition) { printf("SELFTEST FAIL: %s",label); Healthy=false; }
    else printf("SELFTEST PASS: %s",label);
}
stock SelfTest() {
    new npc=NPC_Create("ZS_SelfTestNPC");
    Test(NPC_IsValid(npc),"native NPC creation");
    if(NPC_IsValid(npc)) { NPC_Spawn(npc); NPC_SetSkin(npc,137); NPC_SetPos(npc,2480.0,-1680.0,13.5); NPC_SetHealth(npc,160.0); Test(NPC_IsSpawned(npc) && NPC_GetHealth(npc)==160.0,"native NPC spawn and health"); NPC_Destroy(npc); }
    new hash[65]; SHA256_Hash("token","salt",hash,sizeof hash);
    Test(!strcmp(hash,"3DBAB5F3980EA3B61A05DD676CCA7F1DD5B21C2B1476C3FF2BECA7D942114200",true),"hash interoperability");
    SQL("INSERT INTO accounts(name,salt,token_hash) VALUES('__selftest','salt','0000000000000000000000000000000000000000000000000000000000000000');");
    new id=Scalar("SELECT last_insert_rowid();"),q[500];
    format(q,sizeof q,"INSERT INTO characters(account_id) VALUES(%d);",id); SQL(q);
    format(q,sizeof q,"INSERT INTO inventory(account_id,item,qty) VALUES(%d,0,5),(%d,1,2),(%d,4,2);",id,id,id); SQL(q);
    new p=MAX_PLAYERS-1; Account[p]=id; Auth[p]=true; Spawned[p]=false; LoadCharacter(p);
    new v=1; while(v<MAX_VEHICLES && !VehicleID[v]) v++;
    Test(v<MAX_VEHICLES,"persistent vehicle creation");
    if(v<MAX_VEHICLES) {
        VLocked[v]=false; // Existing cargo fixtures exercise transfers, not lock picking.
        Test(Transfer(p,true,v,0,3,false),"atomic deposit");
        Test(ItemQty(p,0)==2,"deposit debits inventory");
        Test(!Transfer(p,true,v,0,4,true),"underflow rollback");
        Test(ItemQty(p,0)==2,"rollback preserves inventory");
        Test(Transfer(p,true,v,0,3,true),"atomic withdrawal");
        Test(ItemQty(p,0)==5,"withdrawal restores exact quantity");
        VFuel[v]=17.0;
        Test(VehicleAction(p,v,"refuel"),"refuel transaction");
        format(q,sizeof q,"SELECT CAST(fuel AS INTEGER) FROM vehicles WHERE id=%d;",VehicleID[v]);
        Test(Scalar(q)==42 && VFuel[v]==42.0,"live vehicle state committed before refuel");
    }
    Test(Buy(p,1),"atomic purchase");
    Test(!Consume(p,1),"full thirst does not consume water");
    HP[p]=73.0; Hunger[p]=42.0; PX[p]=1234.0;
    Test(SavePlayer(p),"checkpoint");
    HP[p]=1.0; Hunger[p]=1.0; PX[p]=1.0; LoadCharacter(p);
    Test(HP[p]==73.0 && Hunger[p]==42.0 && PX[p]==1234.0,"persistent player round trip");
    Test(Loot(p,0),"loot transaction");
    Test(!Loot(p,0),"shared cooldown prevents duplicate loot");
    Auth[p]=false;
    AdvancedTest();CoopSelfTest();CampaignTest();MotorTest();CampSelfTest();
    printf("SELFTEST COMPLETE healthy=%d",_:Healthy);
}

stock RestartTest() {
    new p=MAX_PLAYERS-1;
    Account[p]=Scalar("SELECT id FROM accounts WHERE name='__selftest';");
    Test(Account[p]>0 && LoadCharacter(p),"restart account load");
    Test(HP[p]==73.0 && Hunger[p]==42.0 && PX[p]==1234.0,"restart player persistence");
    Test(Cash[p]==540,"restart money persistence");
    Test(ItemQty(p,0)==5 && ItemQty(p,2)==2,"restart inventory persistence");
    Test(Scalar("SELECT CAST(fuel AS INTEGER) FROM vehicles WHERE id=1;")==42,"restart stable car and fuel");
    Test(Scalar("SELECT available_at FROM world_loot WHERE site_id=0;")>gettime(),"restart shared loot cooldown");
    AdvancedRestartTest();CoopRestartTest();CampaignRestartTest();MotorRestartTest();
    printf("RESTART COMPLETE healthy=%d",_:Healthy);
}
stock CrashProbe() {
    SQL("INSERT INTO accounts(name,salt,token_hash) VALUES('__crash','salt','0000000000000000000000000000000000000000000000000000000000000000');");
    new id=Scalar("SELECT last_insert_rowid();"),q[400];
    format(q,sizeof q,"INSERT INTO characters(account_id) VALUES(%d);",id); SQL(q);
    format(q,sizeof q,"INSERT INTO inventory(account_id,item,qty) VALUES(%d,0,10);",id); SQL(q);
    new p=MAX_PLAYERS-1; Account[p]=id; Auth[p]=true; LoadCharacter(p);
    Test(Transfer(p,false,1,0,5,false),"pre-crash committed transfer");
    SQL("BEGIN IMMEDIATE;");
    format(q,sizeof q,"UPDATE inventory SET qty=0 WHERE account_id=%d;",id); SQL(q);
    SQL("UPDATE base_cargo SET qty=500 WHERE base_id=1 AND item=0;");
    SQL("DELETE FROM event_claims;"); SQL("UPDATE world_event SET claimed_by=NULL;");
    SQL("UPDATE character_coop SET role=0;"); SQL("UPDATE facilities SET stored=4;");
    SQL("UPDATE districts SET powered=0,threat=10,defense=0;");SQL("DELETE FROM radio_claims;");SQL("UPDATE radio_job SET phase=0;");
    SQL("UPDATE evac_members SET rewarded=0;");SQL("UPDATE battery_packs SET charge=0;");SQL("UPDATE world_traces SET claimed_by=NULL;");
    SQL("UPDATE vehicle_keys SET epoch=epoch+500;");SQL("DELETE FROM vehicle_components;");
    SQL("UPDATE vehicle_tuning SET colour1=99;");SQL("UPDATE vehicle_garage SET parked=1;");SQL("UPDATE lockpick_tools SET qty=0;");
    Healthy=false; Auth[p]=false;
    print("CRASH_READY: uncommitted transfer must roll back after SIGKILL");
}

stock TestCharacter(playerid,const name[]) {
    new q[400]; format(q,sizeof q,"INSERT INTO accounts(name,salt,token_hash) VALUES('%s','salt','0000000000000000000000000000000000000000000000000000000000000000');",name); SQL(q);
    Account[playerid]=Scalar("SELECT last_insert_rowid();");
    format(q,sizeof q,"INSERT INTO characters(account_id) VALUES(%d);",Account[playerid]); SQL(q);
    Auth[playerid]=true; Spawned[playerid]=false; LoadCharacter(playerid);
}
stock AdvancedTest() {
    new p=MAX_PLAYERS-2,peer=MAX_PLAYERS-3,q[450];
    TestCharacter(p,"__advanced"); TestCharacter(peer,"__peer");
    format(q,sizeof q,"INSERT INTO inventory VALUES(%d,9,4),(%d,5,5),(%d,6,2),(%d,4,1),(%d,1,1),(%d,8,1);",Account[p],Account[p],Account[p],Account[p],Account[p],Account[p]);SQL(q);
    Test(Craft(p,0) && ItemQty(p,10)==1,"bandage crafting atomically consumes cloth");
    Test(Craft(p,1) && ItemQty(p,11)==1,"splint crafting");
    Test(Craft(p,2),"molotov crafting persists weapon grant");
    format(q,sizeof q,"SELECT ammo FROM weapons WHERE account_id=%d AND slot=8 AND weapon=18;",Account[p]); Test(Scalar(q)==1,"crafted molotov durable ammo");
    Test(Craft(p,3) && ItemQty(p,8)==1,"bat crafting retains tools");
    new revision=Revision[p]; Test(!Craft(p,3) && Revision[p]==revision && XP[p][1]==40,"failed crafting rolls back materials, XP and revision");
    HP[p]=50.0; Bleeding[p]=true;Fracture[p]=true;XP[p][2]=200;
    Test(Consume(p,10) && !Bleeding[p] && Fracture[p] && HP[p]==57.0,"bandage heals bleeding with medicine bonus");
    Test(Consume(p,11) && !Fracture[p],"splint cure");
    format(q,sizeof q,"INSERT INTO inventory VALUES(%d,2,1);",Account[p]);SQL(q);HP[p]=50.0;
    Test(Consume(p,2) && HP[p]==85.0 && XP[p][2]==218,"medicine level increases healing and persists XP");
    Armour[p]=20.0;Hurt(p,1.0);Test(HP[p]==84.0 && Armour[p]==20.0 && !Bleeding[p] && !Fracture[p],"internal damage bypasses armour without inventing injuries");
    XP[p][0]=500;XP[p][1]=500;
    Test(RepairTime(p)==3600 && floatabs(NeedsRate(p)-0.7)<0.0001,"skills change repair time and needs rate");
    Test(BeginPlayer(p) && StageXP(p,1,10) && CommitPlayer(p,"skill_cap"),"XP cap transaction");AcceptXP(p,1,10);Test(XP[p][1]==500,"skill maximum level five");
    format(q,sizeof q,"DELETE FROM inventory WHERE account_id=%d;",Account[p]);SQL(q);
    format(q,sizeof q,"INSERT INTO inventory VALUES(%d,0,18),(%d,9,2);",Account[p],Account[p]);SQL(q);
    Test(BagSize(p)==20 && Craft(p,0) && BagSize(p)==19,"crafting at full capacity accounts for consumed inputs");
    format(q,sizeof q,"DELETE FROM inventory WHERE account_id=%d;",Account[p]);SQL(q);
    format(q,sizeof q,"INSERT INTO inventory VALUES(%d,5,1);",Account[p]);SQL(q);
    new v=1;while(v<MAX_VEHICLES && !VehicleID[v]) v++;
    Test(v<MAX_VEHICLES && Transfer(p,true,v,5,1,false),"first player deposits last wood");
    Test(Transfer(peer,true,v,5,1,true),"second player receives shared last item");
    Test(!Transfer(p,true,v,5,1,true) && ItemQty(p,5)==0 && ItemQty(peer,5)==1,"two accounts cannot withdraw the same last item");
    Test(Loot(p,1) && !Loot(peer,1),"two accounts cannot claim same world cache");
    HP[p]=73.0;Bleeding[p]=true;Fracture[p]=true;
    Test(SavePlayer(p),"save persistent wounds and skills");
    Bleeding[p]=false;Fracture[p]=false;XP[p][2]=0;LoadCharacter(p);
    Test(Bleeding[p] && Fracture[p] && XP[p][2]==218,"wounds and medicine survive reload");
    Auth[p]=false;Auth[peer]=false;
}
stock AdvancedRestartTest() {
    new p=MAX_PLAYERS-2,q[180];Account[p]=Scalar("SELECT id FROM accounts WHERE name='__advanced';");
    Test(Account[p]>0 && LoadCharacter(p) && Bleeding[p] && Fracture[p],"process restart preserves injuries");
    Test(XP[p][0]==500 && XP[p][1]==500 && XP[p][2]==218,"process restart preserves three skills");
    format(q,sizeof q,"SELECT ammo FROM weapons WHERE account_id=%d AND slot=8;",Account[p]);Test(Scalar(q)==1,"process restart preserves crafted weapon");
    Test(Scalar("SELECT qty FROM inventory WHERE account_id=(SELECT id FROM accounts WHERE name='__peer') AND item=5;")==1,"process restart preserves shared transfer recipient");
}
stock MigrationTest(bool:oldWounds=false) {
    new p=MAX_PLAYERS-1;Account[p]=Scalar("SELECT id FROM accounts WHERE name='Legacy_Player';");
    Test(Account[p]>0 && LoadCharacter(p) && Cash[p]==1234 && HP[p]==73.0,"v1 migration preserves player");
    Test(Bleeding[p]==oldWounds && Fracture[p]==oldWounds,"migration initializes or preserves injuries");
    if(oldWounds) Test(XP[p][2]==217,"v2 migration preserves medicine skill");
    Test(ItemQty(p,0)==4,"v1 migration preserves inventory");
    Test(Scalar("SELECT qty FROM vehicle_cargo WHERE vehicle_id=1 AND item=5;")==3,"v1 migration preserves stable cargo");
    if(fexist("v3migrationcheck.flag")) Test(Role[p]==2 && DownUntil[p]>0,"schema 3 cooperative state preserved");
    printf("MIGRATION COMPLETE healthy=%d",_:Healthy);
}
