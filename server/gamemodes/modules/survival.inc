#define ZCOUNT 40
new Zombie[ZCOUNT],ZTarget[ZCOUNT],ZCreated[ZCOUNT];
new const Float:Sites[10][3]={{1350.0,-1640.0,13.5},{1160.0,-1340.0,13.6},{-1060.0,-1220.0,129.2},{-2160.0,-2415.0,30.6},{-2640.0,620.0,14.4},{-1680.0,80.0,3.5},{185.0,1790.0,17.6},{315.0,2490.0,16.5},{2200.0,1665.0,11.0},{1035.0,2130.0,10.8}};
new Seconds;
stock Hurt(playerid,Float:amount,bool:physical=false) {
    Search[playerid]=-1; RepairTarget[playerid]=0;
    if(physical && Armour[playerid]>0.0) { new Float:used=amount<Armour[playerid] ? amount:Armour[playerid]; Armour[playerid]-=used; amount-=used; }
    HP[playerid]-=amount; if(HP[playerid]<0.0) HP[playerid]=0.0;
    if(physical) ApplyInjury(playerid,amount);
    SetPlayerArmour(playerid,Armour[playerid]); SetPlayerHealth(playerid,HP[playerid]);
}
stock bool:Consume(playerid,item) {
    if(item!=0 && item!=1 && item!=2 && item!=3 && item!=10 && item!=11) return false;
    new Float:hp=HP[playerid],Float:h=Hunger[playerid],Float:t=Thirst[playerid],Float:infection=Infection[playerid];
    new bool:bleed=Bleeding[playerid],bool:fracture=Fracture[playerid],award;
    switch(item) {
        case 0: { if(h>=100.0) return false; h+=45.0; if(h>100.0) h=100.0; }
        case 1: { if(t>=100.0) return false; t+=55.0; if(t>100.0) t=100.0; }
        case 2: { if(hp>=100.0) return false; hp+=25.0+5.0*SkillLevel(playerid,2); if(hp>100.0) hp=100.0; award=8; }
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
    format(q,sizeof q,"UPDATE world_loot SET available_at=CAST((julianday('now')-2440587.5)*86400 AS INTEGER)+1800 WHERE site_id=%d AND available_at<=CAST((julianday('now')-2440587.5)*86400 AS INTEGER);",site);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    new item=site==2 || site==3 ? 0:site==4 ? 3:site==6 || site==7 ? 4:2;
    if(!Grant(playerid,item,2)) return Rollback();
    format(q,sizeof q,"UPDATE characters SET cash=cash+50,survival=MIN(500,survival+10) WHERE account_id=%d;",Account[playerid]);
    if(!SQL(q) || !CommitPlayer(playerid,"loot")) return Rollback();
    Cash[playerid]+=50; XP[playerid][0]+=10; if(XP[playerid][0]>500) XP[playerid][0]=500; GivePlayerMoney(playerid,50); return true;
}
stock ClosestHuman(Float:x,Float:y,Float:z,Float:range) {
    new best=INVALID_PLAYER_ID; new Float:nearest=range*range;
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && GetPlayerInterior(p)==0 && GetPlayerVirtualWorld(p)==0) {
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
    for(new p;p<MAX_PLAYERS;p++) {
        if(IsPlayerConnected(p) && !IsPlayerNPC(p) && !Auth[p] && gettime()-Joined[p]>60) Kick(p);
        if(!Auth[p] || !Spawned[p]) continue;
        Capture(p);
        TickRepair(p);
        new Float:needRate=NeedsRate(p);
        Hunger[p]-=100.0*needRate/2400.0; Thirst[p]-=100.0*needRate/1500.0;
        if(Hunger[p]<0.0) Hunger[p]=0.0; if(Thirst[p]<0.0) Thirst[p]=0.0;
        if(Hunger[p]<=0.0 || Thirst[p]<=0.0) Hurt(p,2.0);
        if(Infection[p]>0.0) { Infection[p]+=100.0/900.0; if(Infection[p]>100.0) Infection[p]=100.0; if(Infection[p]>=100.0) Hurt(p,2.0); }
        if(Bleeding[p] && Seconds%5==0) Hurt(p,1.0);
        new hud[160]; format(hud,sizeof hud,"Food %.0f | Water %.0f | Infection %.0f | Bleed %d | Fracture %d | /help",Hunger[p],Thirst[p],Infection[p],_:Bleeding[p],_:Fracture[p]); GameTextForPlayer(p,hud,1100,3);
        if(Search[p]>=0) {
            new site=Search[p];
            if(GetPlayerState(p)!=PLAYER_STATE_ONFOOT || !IsPlayerInRangeOfPoint(p,6.0,Sites[site][0],Sites[site][1],Sites[site][2])) { Search[p]=-1; continue; }
            if(gettime()-SearchStarted[p]>=5) { Search[p]=-1; SendClientMessage(p,COLOR,Loot(p,site) ? "Supplies collected (+$50). Saved atomically.":"Site cooling down, bag full or storage unavailable."); }
        }
        if(GetPlayerState(p)==PLAYER_STATE_DRIVER) {
            new v=GetPlayerVehicleID(p);
            if(VehicleID[v] && !VDead[v]) {
                new engine,lights,alarm,doors,bonnet,boot,objective; GetVehicleParamsEx(v,engine,lights,alarm,doors,bonnet,boot,objective);
                if(engine==1) {
                    VFuel[v]-=100.0/2100.0; VBattery[v]-=0.025; VEngine[v]-=0.01;
                    if(VFuel[v]<0.0) VFuel[v]=0.0; if(VBattery[v]<0.0) VBattery[v]=0.0; if(VEngine[v]<0.0) VEngine[v]=0.0;
                    if(VFuel[v]<=0.0 || VBattery[v]<=0.0 || VEngine[v]<=0.0) SetVehicleParamsEx(v,0,lights,alarm,doors,bonnet,boot,objective);
                }
            }
        }
    }
    if(Seconds%3==0) {
        new humans[MAX_PLAYERS],count;
        for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && NearBase(p)==0 && GetPlayerInterior(p)==0) humans[count++]=p;
        if(count>0) for(new i;i<ZCOUNT;i++) if(!NPC_IsValid(Zombie[i])) {
            new target=humans[random(count)]; new Float:x,Float:y,Float:z; GetPlayerPos(target,x,y,z);
            new name[24]; format(name,sizeof name,"ZS_Zombie_%d",i); Zombie[i]=NPC_Create(name);
            if(NPC_IsValid(Zombie[i])) { NPC_Spawn(Zombie[i]); NPC_SetSkin(Zombie[i],random(2) ? 137:78); NPC_SetPos(Zombie[i],x+float(random(20)-10),y+18.0,z); NPC_SetHealth(Zombie[i],160.0); ZCreated[i]=gettime(); ZTarget[i]=INVALID_PLAYER_ID; }
            break;
        }
    }
    for(new i;i<ZCOUNT;i++) if(NPC_IsValid(Zombie[i])) {
        new n=Zombie[i];
        if(NPC_IsDead(n)) { NPC_Destroy(n); Zombie[i]=INVALID_PLAYER_ID; continue; }
        new Float:x,Float:y,Float:z; NPC_GetPos(n,x,y,z); new target=ClosestHuman(x,y,z,120.0);
        if(target==INVALID_PLAYER_ID || gettime()-ZCreated[i]>600) { NPC_Destroy(n); Zombie[i]=INVALID_PLAYER_ID; continue; }
        if(NearBase(target)>0) { NPC_Destroy(n); Zombie[i]=INVALID_PLAYER_ID; continue; }
        new blocked=-1;
        for(new s;s<STRUCTURES;s++) if(StructureDB[s] && StructureHP[s]>0.0 && floatsqroot((x-StructurePos[s][0])*(x-StructurePos[s][0])+(y-StructurePos[s][1])*(y-StructurePos[s][1])+(z-StructurePos[s][2])*(z-StructurePos[s][2]))<3.0) { blocked=s; break; }
        if(blocked>=0 && Seconds%2==0) {
            StructureHP[blocked]-=5.0; if(StructureHP[blocked]<0.0) StructureHP[blocked]=0.0;
            new q[180]; format(q,sizeof q,"UPDATE structures SET hp=%.2f WHERE id=%d;",StructureHP[blocked],StructureDB[blocked]); SQL(q);
            NPC_StopMove(n); NPC_MeleeAttack(n,1000);
            if(StructureHP[blocked]<=0.0) DestroyObject(StructureObject[blocked]);
        } else if(IsPlayerInRangeOfPoint(target,2.2,x,y,z)) {
            NPC_StopMove(n); NPC_MeleeAttack(n,1000);
            if(Seconds%2==0) { Hurt(target,8.0,true); if(Infection[target]<=0.0 && random(100)<30) Infection[target]=1.0; }
        } else if(ZTarget[i]!=target || !NPC_IsMoving(n)) { NPC_MoveToPlayer(n,target,NPC_MOVE_TYPE_WALK,NPC_MOVE_SPEED_AUTO,1.5,500,true); ZTarget[i]=target; }
    }
    if(Seconds%5==0) { SQL("UPDATE bases SET fuel=MAX(0,fuel-0.27777778),power=CASE WHEN fuel<=0.27777778 THEN 0 ELSE power END WHERE power=1;"); RefreshGenerators(); }
    return 1;
}
forward Checkpoint();
public Checkpoint() {
    if(!Healthy) return 0;
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p]) if(!SavePlayer(p)) return 0;
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v]) if(!SaveVehicle(v)) return 0;
    return 1;
}
public OnNPCDeath(npcid,killerid,WEAPON:reason) {
    #pragma unused npcid,reason
    if(killerid>=0 && killerid<MAX_PLAYERS && Auth[killerid]) {
        if(BeginPlayer(killerid)) { if(Grant(killerid,random(2),1) && StageXP(killerid,0,5) && CommitPlayer(killerid,"zombie_drop")) AcceptXP(killerid,0,5); else Rollback(); }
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
