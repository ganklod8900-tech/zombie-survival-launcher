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
    Healthy=false; Auth[p]=false;
    print("CRASH_READY: uncommitted transfer must roll back after SIGKILL");
}
