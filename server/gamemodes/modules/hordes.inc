stock InfectedNear(Float:x,Float:y,Float:z,Float:radius,skip=-1) {
    new count;
    for(new i;i<ZCOUNT;i++) if(i!=skip && NPC_IsValid(Zombie[i]) && !NPC_IsDead(Zombie[i])) {
        new Float:a,Float:b,Float:c;
        NPC_GetPos(Zombie[i],a,b,c);
        if((a-x)*(a-x)+(b-y)*(b-y)+(c-z)*(c-z)<radius*radius) count++;
    }
    return count;
}
stock bool:InfectedSpawnPoint(Float:x,Float:y,Float:z,&Float:sx,&Float:sy,&Float:sz) {
    for(new attempt;attempt<16;attempt++) {
        new Float:angle=float(random(360)),Float:distance=65.0+float(random(26));
        sx=x+floatsin(angle,degrees)*distance;
        sy=y+floatcos(angle,degrees)*distance;
        if(sx>-2950.0 && sx<2950.0 && sy>-2950.0 && sy<2950.0 && TerrainWalkable(sx,sy,sz) && floatabs(sz+0.9-z)<12.0 && CampPerimeter(sx,sy)<0 && WorldRefugeAt(sx,sy,sz+0.9,75.0)<0) return true;
    }
    return false;
}
stock bool:GroundInfected(npcid) {
    new Float:x,Float:y,Float:z,Float:ground;
    if(!NPC_GetPos(npcid,x,y,z) || !TerrainWalkable(x,y,ground) || floatabs(z-ground-0.9)>4.0) return false;
    NPC_SetPos(npcid,x,y,ground+0.9);
    return true;
}
// All zombies stay within the pinned 40-NPC budget, including noise-driven bursts.
stock TickHordes() {
    if(Seconds%3==0) {
        new humans[MAX_PLAYERS],count,alive;
        for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && !DownUntil[p] && !IsCampProtected(p) && NearBase(p)==0 && SafeDistrict(p)<0 && GetPlayerInterior(p)==0 && GetPlayerVirtualWorld(p)==0) humans[count++]=p;
        for(new i;i<ZCOUNT;i++) if(NPC_IsValid(Zombie[i])) alive++;
        if(count>0 && alive<ZombieLimit) {
            new target=humans[random(count)],Float:x,Float:y,Float:z;
            GetPlayerPos(target,x,y,z);
            new noise=HeardNoise(x,y,z),burst=noise>=0 ? 3:1;
            for(new s;s<10;s++) if(SiteRisk[s]==3 && Difficulty>0 && IsPlayerInRangeOfPoint(target,100.0,Sites[s][0],Sites[s][1],Sites[s][2])) burst=3;
            if(EventKind>=0 && EventEnd>gettime() && !EventClaim && IsPlayerInRangeOfPoint(target,100.0,Sites[EventSite][0],Sites[EventSite][1],Sites[EventSite][2])) burst=3;
            new localLimit=Difficulty==0 ? 4:Difficulty==2 ? 8:6;
            if(WorldZoneAt(x,y,z)>=0) {burst=3;localLimit+=2;}
            new nearby=InfectedNear(x,y,z,110.0);
            for(new i;i<ZCOUNT && burst>0 && alive<ZombieLimit && nearby<localLimit;i++) if(!NPC_IsValid(Zombie[i])) {
                new Float:sx,Float:sy,Float:sz;
                if(!InfectedSpawnPoint(x,y,z,sx,sy,sz)) break;
                new name[24];
                format(name,sizeof name,"ZS_Zombie_%d",i);
                Zombie[i]=NPC_Create(name);
                if(NPC_IsValid(Zombie[i])) {
                    NPC_Spawn(Zombie[i]);
                    ZKind[i]=InfectedKind(i);
                    ZDomain[i]=0;
                    ZScreamAfter[i]=0;
                    NPC_SetSkin(Zombie[i],ZKind[i]==3 ? 264:ZKind[i]==2 ? 230:ZKind[i]==1 ? 68:137);
                    NPC_SetPos(Zombie[i],sx,sy,sz+0.9);
                    NPC_SetHealth(Zombie[i],InfectedHP(ZKind[i]));
                    ZCreated[i]=gettime();
                    ZTarget[i]=INVALID_PLAYER_ID;
                    ZCredited[i]=false;
                    burst--;
                    alive++;
                    nearby++;
                }
            }
        }
    }
    for(new i;i<ZCOUNT;i++) if(NPC_IsValid(Zombie[i])) {
        if(ZDomain[i]==2) {RaidNPCStep(i);continue;}
        if(ZDomain[i]==1 && (ZLocal[i]!=LWHordeEpoch[ZGroup[i]] || LWHordeState[ZGroup[i]]==3)) {NPC_Destroy(Zombie[i]);Zombie[i]=INVALID_PLAYER_ID;continue;}
        new n=Zombie[i];
        if(NPC_IsDead(n) || gettime()-ZCreated[i]>600) {
            NPC_Destroy(n);
            Zombie[i]=INVALID_PLAYER_ID;
            continue;
        }
        new Float:x,Float:y,Float:z;
        if(!GroundInfected(n)) {
            NPC_Destroy(n);Zombie[i]=INVALID_PLAYER_ID;continue;
        }
        NPC_GetPos(n,x,y,z);
        if(LivingProtectedAt(x,y,z) || InfectedNear(x,y,z,25.0,i)>=(Difficulty==0 ? 4:Difficulty==2 ? 8:6)) {
            NPC_Destroy(n);
            Zombie[i]=INVALID_PLAYER_ID;
            continue;
        }
        new target=ClosestHuman(x,y,z,110.0),noise=HeardNoise(x,y,z);
        if(ZDomain[i]==1 && target==INVALID_PLAYER_ID) {
            new Float:tx,Float:ty,Float:tz;HordeNearestTarget(i,tx,ty,tz);NPC_Move(n,tx,ty,tz,InfectedMove(ZKind[i]),NPC_MOVE_SPEED_AUTO,1.0);continue;
        }
        if(target==INVALID_PLAYER_ID && noise<0) {
            NPC_Destroy(n);
            Zombie[i]=INVALID_PLAYER_ID;
            continue;
        }
        if(target!=INVALID_PLAYER_ID && (NearBase(target)>0 || SafeDistrict(target)>=0)) {
            NPC_Destroy(n);
            Zombie[i]=INVALID_PLAYER_ID;
            continue;
        }
        ScreamInfected(i,target,x,y,z);
        new blocked=-1;
        for(new s;s<STRUCTURES;s++) if(StructureDB[s] && StructureHP[s]>0.0 && floatsqroot((x-StructurePos[s][0])*(x-StructurePos[s][0])+(y-StructurePos[s][1])*(y-StructurePos[s][1])+(z-StructurePos[s][2])*(z-StructurePos[s][2]))<3.0) {
            blocked=s;
            break;
        }
        if(blocked>=0 && Seconds%2==0) {
            new Float:hp=StructureHP[blocked]-(ZKind[i]==3 ? 18.0:5.0);
            if(hp<0.0) hp=0.0;
            new q[180];
            format(q,sizeof q,"UPDATE structures SET hp=%.2f WHERE id=%d;",hp,StructureDB[blocked]);
            if(!SQL(q)) return 0;
            StructureHP[blocked]=hp;
            NPC_StopMove(n);
            NPC_MeleeAttack(n,1000);
            if(hp<=0.0) DestroyObject(StructureObject[blocked]);
        }
        else if(target!=INVALID_PLAYER_ID && IsPlayerInRangeOfPoint(target,1.7,x,y,z)) {
            NPC_StopMove(n);
            NPC_MeleeAttack(n,1000);
            if(Seconds%2==0) {
                Hurt(target,InfectedHit(ZKind[i]),true);
                if(Infection[target]<=0.0 && random(100)<30) Infection[target]=1.0;
            }
        }
        else if(noise>=0 && (target==INVALID_PLAYER_ID || !IsPlayerInRangeOfPoint(target,8.0,x,y,z))) {
            if(ZTarget[i]!=-2 || !NPC_IsMoving(n) || Seconds%2==0) NPC_Move(n,NoisePos[noise][0],NoisePos[noise][1],NoisePos[noise][2],InfectedMove(ZKind[i]),NPC_MOVE_SPEED_AUTO,2.0);
            ZTarget[i]=-2;
        }
        else if(target!=INVALID_PLAYER_ID && (ZTarget[i]!=target || !NPC_IsMoving(n))) {
            NPC_MoveToPlayer(n,target,InfectedMove(ZKind[i]),NPC_MOVE_SPEED_AUTO,1.5,500,true);
            ZTarget[i]=target;
        }
    }
    return 1;
}
stock DistrictNPCCount(d) {
    new count;
    for(new i;i<ZCOUNT;i++) if(NPC_IsValid(Zombie[i]) && !NPC_IsDead(Zombie[i])) {
        new Float:x,Float:y,Float:z;
        NPC_GetPos(Zombie[i],x,y,z);
        if(DistrictAt(x,y,z)==d) count++;
    }
    return count;
}
