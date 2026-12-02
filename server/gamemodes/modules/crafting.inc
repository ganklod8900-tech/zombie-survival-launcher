stock FindRecipe(const name[]) {
    if(!strcmp(name,"bandage",true)) return 0;
    if(!strcmp(name,"splint",true)) return 1;
    if(!strcmp(name,"molotov",true)) return 2;
    if(!strcmp(name,"bat",true)) return 3;
    return -1;
}
stock bool:PoweredWorkshop(playerid) {
    new base=NearBase(playerid); if(!base || GridOff || !BlackoutLine(base-1,4)) return false;
    new q[300];format(q,sizeof q,"SELECT count(*) FROM bases WHERE id=%d AND generator=1 AND power=1 AND fuel>0 AND EXISTS(SELECT 1 FROM facilities WHERE base_id=%d AND kind=2);",base,base); return Scalar(q)==1;
}
stock bool:Craft(playerid,recipe) {
    if(recipe<0 || recipe>3 || !BeginPlayer(playerid)) return false;
    new cost[ITEMS],output=-1,weapon,slot;
    switch(recipe) {
        case 0: { cost[9]=2; output=10; }
        case 1: { cost[5]=2; cost[9]=1; output=11; }
        case 2: { cost[4]=1; cost[9]=1; cost[1]=1; weapon=18; slot=8; }
        case 3: { if(ItemQty(playerid,8)<1) return Rollback(); cost[5]=3;cost[6]=1;weapon=5;slot=1; }
    }
    for(new item;item<ITEMS;item++) if(cost[item] && !Spend(playerid,item,cost[item])) return Rollback();
    if(output>=0 && !Grant(playerid,output,1)) return Rollback();
    if(weapon) {
        new q[350];
        format(q,sizeof q,"INSERT OR IGNORE INTO weapons(account_id,slot,weapon,ammo) VALUES(%d,%d,0,0);",Account[playerid],slot); if(!SQL(q)) return Rollback();
        format(q,sizeof q,"UPDATE weapons SET ammo=CASE WHEN weapon=%d THEN MIN(9999,ammo+1) ELSE 1 END,weapon=%d WHERE account_id=%d AND slot=%d;",weapon,weapon,Account[playerid],slot);if(!SQL(q)) return Rollback();
    }
    if(!StageXP(playerid,1,10) || !CommitPlayer(playerid,"craft")) return Rollback();
    AcceptXP(playerid,1,10);
    if(weapon && Spawned[playerid]) {
        // Do not overwrite the durable grant with a stale client report in
        // another immediate command while the network grant is in flight.
        WeaponPendingUntil[playerid][slot]=GetTickCount()+3000;
        GivePlayerWeapon(playerid,WEAPON:weapon,1);
    }
    return true;
}
