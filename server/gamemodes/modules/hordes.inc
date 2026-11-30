// All zombies stay within the pinned 40-NPC budget, including noise-driven bursts.
stock TickHordes() {
    if(Seconds%3==0) {
        new humans[MAX_PLAYERS],count,alive;
        for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && !DownUntil[p] && NearBase(p)==0 && GetPlayerInterior(p)==0 && GetPlayerVirtualWorld(p)==0) humans[count++]=p;
        for(new i;i<ZCOUNT;i++) if(NPC_IsValid(Zombie[i])) alive++;
        if(count>0 && alive<ZombieLimit) {
            new target=humans[random(count)],Float:x,Float:y,Float:z;GetPlayerPos(target,x,y,z);
            new noise=HeardNoise(x,y,z),burst=noise>=0 ? 3:1;
            for(new s;s<10;s++) if(SiteRisk[s]==3 && Difficulty>0 && IsPlayerInRangeOfPoint(target,100.0,Sites[s][0],Sites[s][1],Sites[s][2])) burst=3;
            if(EventKind>=0 && EventEnd>gettime() && !EventClaim && IsPlayerInRangeOfPoint(target,100.0,Sites[EventSite][0],Sites[EventSite][1],Sites[EventSite][2])) burst=3;
            for(new i;i<ZCOUNT && burst>0 && alive<ZombieLimit;i++) if(!NPC_IsValid(Zombie[i])) {
                new name[24];format(name,sizeof name,"ZS_Zombie_%d",i);Zombie[i]=NPC_Create(name);
                if(NPC_IsValid(Zombie[i])) {NPC_Spawn(Zombie[i]);NPC_SetSkin(Zombie[i],random(2) ? 137:78);NPC_SetPos(Zombie[i],x+float(random(40)-20),y+35.0+float(random(20)),z);NPC_SetHealth(Zombie[i],Difficulty==0 ? 100.0:Difficulty==2 ? 200.0:160.0);ZCreated[i]=gettime();ZTarget[i]=INVALID_PLAYER_ID;ZCredited[i]=false;burst--;alive++;}
            }
        }
    }
    for(new i;i<ZCOUNT;i++) if(NPC_IsValid(Zombie[i])) {
        new n=Zombie[i];if(NPC_IsDead(n) || gettime()-ZCreated[i]>600) {NPC_Destroy(n);Zombie[i]=INVALID_PLAYER_ID;continue;}
        new Float:x,Float:y,Float:z;NPC_GetPos(n,x,y,z);new target=ClosestHuman(x,y,z,Difficulty==0 ? 35.0:65.0),noise=HeardNoise(x,y,z);
        if(target==INVALID_PLAYER_ID && noise<0) {NPC_Destroy(n);Zombie[i]=INVALID_PLAYER_ID;continue;}
        if(target!=INVALID_PLAYER_ID && NearBase(target)>0) {NPC_Destroy(n);Zombie[i]=INVALID_PLAYER_ID;continue;}
        new blocked=-1;
        for(new s;s<STRUCTURES;s++) if(StructureDB[s] && StructureHP[s]>0.0 && floatsqroot((x-StructurePos[s][0])*(x-StructurePos[s][0])+(y-StructurePos[s][1])*(y-StructurePos[s][1])+(z-StructurePos[s][2])*(z-StructurePos[s][2]))<3.0) {blocked=s;break;}
        if(blocked>=0 && Seconds%2==0) {
            new Float:hp=StructureHP[blocked]-5.0;if(hp<0.0) hp=0.0;
            new q[180];format(q,sizeof q,"UPDATE structures SET hp=%.2f WHERE id=%d;",hp,StructureDB[blocked]);if(!SQL(q)) return 0;StructureHP[blocked]=hp;
            NPC_StopMove(n);NPC_MeleeAttack(n,1000);if(hp<=0.0) DestroyObject(StructureObject[blocked]);
        }else if(target!=INVALID_PLAYER_ID && IsPlayerInRangeOfPoint(target,2.2,x,y,z)) {
            NPC_StopMove(n);NPC_MeleeAttack(n,1000);if(Seconds%2==0) {Hurt(target,Difficulty==0 ? 5.0:Difficulty==2 ? 12.0:8.0,true);if(Infection[target]<=0.0 && random(100)<30) Infection[target]=1.0;}
        }else if(noise>=0 && (target==INVALID_PLAYER_ID || !IsPlayerInRangeOfPoint(target,8.0,x,y,z))) {
            if(ZTarget[i]!=-2 || !NPC_IsMoving(n) || Seconds%2==0) NPC_Move(n,NoisePos[noise][0],NoisePos[noise][1],NoisePos[noise][2],NPC_MOVE_TYPE_JOG,NPC_MOVE_SPEED_AUTO,2.0);ZTarget[i]=-2;
        }else if(target!=INVALID_PLAYER_ID && (ZTarget[i]!=target || !NPC_IsMoving(n))) {NPC_MoveToPlayer(n,target,Difficulty==2 ? NPC_MOVE_TYPE_JOG:NPC_MOVE_TYPE_WALK,NPC_MOVE_SPEED_AUTO,1.5,500,true);ZTarget[i]=target;}
    }
    return 1;
}
