new LWHordeNode[3];
new const Float:LWHordeNodes[3][3][3]={
    {
        {
            1350.0,-1640.0,13.5
        }
        ,{
            1800.0,-1700.0,13.5
        }
        ,{
            2300.0,-1650.0,13.5
        }
    }
    ,{
        {
            -2160.0,-2415.0,30.6
        }
        ,{
            -2200.0,-2200.0,30.6
        }
        ,{
            -2110.0,-2350.0,30.6
        }
    }
    ,{
        {
            2200.0,1665.0,11.0
        }
        ,{
            2100.0,1300.0,10.8
        }
        ,{
            2100.0,1100.0,10.8
        }
    }
}
;
stock bool:HordeRefresh() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT id,state,target,strength,kills,epoch,x,y,z,node FROM lws_hordes ORDER BY id;");
    if(!r||DB_GetRowCount(r)!=3){
        if(r)DB_FreeResultSet(r);
        return false;
    }
    for(new i;i<3;i++){
        new h=DB_GetFieldInt(r,0);
        LWHordeState[h]=DB_GetFieldInt(r,1);
        LWHordeTarget[h]=DB_GetFieldInt(r,2);
        LWHordeStrength[h]=DB_GetFieldInt(r,3);
        LWHordeKills[h]=DB_GetFieldInt(r,4);
        LWHordeEpoch[h]=DB_GetFieldInt(r,5);
        LWHordeNode[h]=DB_GetFieldInt(r,9);
        for(new k;k<3;k++)LWHordePos[h][k]=DB_GetFieldFloat(r,6+k);
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    return true;
}
stock bool:LivingProtectedAt(Float:x,Float:y,Float:z) {
    new c=CampAt(x,y,z);
    return c>=0&&(!LivingReady||LWDefense[c]>0)||WorldRefugeAt(x,y,z)>=0;
}
stock HordeWarn(h,const text[]) {
#pragma unused h
    for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p]&&!IsPlayerNPC(p))HudNotice(p,text,8);
}
stock HordeKilled(slot) {
    if(ZDomain[slot]!=1)return 0;
    new q[200];
    format(q,sizeof q,"UPDATE lws_hordes SET kills=MIN(strength,kills+1) WHERE id=%d AND epoch=%d AND state IN(0,1,2);",ZGroup[slot],ZLocal[slot]);
    return SQL(q);
}
stock HordeNearestTarget(slot,&Float:x,&Float:y,&Float:z) {
    new h=ZGroup[slot],c=LWHordeTarget[h];
    x=CampPos[c][0]-65.0;
    y=CampPos[c][1];
    z=CampPos[c][2];
    if(LWHordeState[h]==0){
        x=LWHordePos[h][0];
        y=LWHordePos[h][1];
        z=LWHordePos[h][2];
    }
    else if(LWDefense[c]<=0){
        x=CampPos[c][0];
        y=CampPos[c][1];
    }
    new Float:ground;
    if(TerrainWalkable(x,y,ground))z=ground+0.9;
}
stock HordeSpawn(h,bool:force=false) {
    new c=LWHordeTarget[h],bool:nearby=force;
    for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p]&&!IsPlayerNPC(p)&&GetPlayerVirtualWorld(p)==0&&IsPlayerInRangeOfPoint(p,220.0,LWHordeState[h]==0?LWHordePos[h][0]:CampPos[c][0],LWHordeState[h]==0?LWHordePos[h][1]:CampPos[c][1],LWHordeState[h]==0?LWHordePos[h][2]:CampPos[c][2])){
        nearby=true;
        break;
    }
    if(!nearby)return 0;
    new alive,total;
    for(new s;s<ZCOUNT;s++)if(NPC_IsValid(Zombie[s])){
        total++;
        if(ZDomain[s]==1&&ZGroup[s]==h&&ZLocal[s]==LWHordeEpoch[h]&&!NPC_IsDead(Zombie[s]))alive++;
    }
    new cap=Difficulty==0?4:6;
    while(alive<cap&&alive<LWHordeStrength[h]-LWHordeKills[h]&&total<ZombieLimit){
        new slot=-1;
        for(new s;s<ZCOUNT;s++)if(!NPC_IsValid(Zombie[s])){
            slot=s;
            break;
        }
        if(slot<0)break;
        new Float:x=LWHordeState[h]==0?LWHordePos[h][0]+float(random(13)-6):CampPos[c][0]-82.0-float(random(6)),Float:y=LWHordeState[h]==0?LWHordePos[h][1]+float(random(13)-6):CampPos[c][1]+float(random(13)-6),Float:z;
        if(!TerrainWalkable(x,y,z)||WorldRefugeAt(x,y,z+0.9,75.0)>=0)break;
        new name[24];
        format(name,sizeof name,"ZS_Migrate_%d_%d",h,slot);
        new n=NPC_Create(name);
        if(!NPC_IsValid(n))break;
        Zombie[slot]=n;
        ZDomain[slot]=1;
        ZGroup[slot]=h;
        ZLocal[slot]=LWHordeEpoch[h];
        ZKind[slot]=slot%4;
        ZCreated[slot]=gettime();
        ZCredited[slot]=false;
        ZScreamAfter[slot]=0;
        NPC_Spawn(n);
        ResetInfectedSenses(slot);
        NPC_SetSkin(n,ZKind[slot]==3?264:ZKind[slot]==2?230:ZKind[slot]==1?68:137);
        NPC_SetPos(n,x,y,z+0.9);
        NPC_SetHealth(n,InfectedHP(ZKind[slot]));
        alive++;
        total++;
    }
    return 1;
}
stock bool:HordeTick(seconds,bool:force=false) {
    if(!force&&!LivingHumans())return true;
    if(!SQL("BEGIN IMMEDIATE;"))return false;
    new q[500];
    for(new h;h<3;h++) {
        format(q,sizeof q,"SELECT state,remaining,target,node,epoch,strength,kills FROM lws_hordes WHERE id=%d;",h);
        new DBResult:r=DB_ExecuteQuery(Database,q);
        if(!r)return Rollback();
        new phaseState=DB_GetFieldInt(r,0),remaining=DB_GetFieldInt(r,1),c=DB_GetFieldInt(r,2),node=DB_GetFieldInt(r,3),epoch=DB_GetFieldInt(r,4),strength=DB_GetFieldInt(r,5),kills=DB_GetFieldInt(r,6);
        DB_FreeResultSet(r);
        remaining-=seconds;
        if(phaseState==0){
            new next=(node+1)%3;
            new Float:dx=LWHordeNodes[h][next][0]-LWHordePos[h][0],Float:dy=LWHordeNodes[h][next][1]-LWHordePos[h][1],Float:dist=floatsqroot(dx*dx+dy*dy),Float:x=LWHordePos[h][0],Float:y=LWHordePos[h][1],Float:z=LWHordePos[h][2];
            if(dist<float(seconds)*4.0){
                x=LWHordeNodes[h][next][0];
                y=LWHordeNodes[h][next][1];
                node=next;
            }
            else if(dist>0.0){
                x+=dx/dist*float(seconds)*4.0;
                y+=dy/dist*float(seconds)*4.0;
            }
            new Float:ground;
            if(TerrainWalkable(x,y,ground))z=ground+0.9;
            format(q,sizeof q,"UPDATE lws_hordes SET x=%.4f,y=%.4f,z=%.4f,node=%d WHERE id=%d;",x,y,z,node,h);
            if(!SQL(q))return Rollback();
            remaining-=seconds*(LWHeat[h]/40);
            if(kills>=strength){
                phaseState=3;
                remaining=420;
            }
            else if(remaining<=0){
                c=h;
                phaseState=1;
                remaining=120;
                epoch++;
                kills=0;
                strength=Difficulty==0?6:Difficulty==2?12:8;
                new text[320];
                format(text,sizeof text,"Орда идёт к лагерю «%s». Готовь оборону",CampNames[c]);
                HordeWarn(h,text);
            }
        }
        else if(phaseState==1){
            new Float:dx=CampPos[c][0]-90.0-LWHordePos[h][0],Float:dy=CampPos[c][1]-LWHordePos[h][1],Float:dist=floatsqroot(dx*dx+dy*dy),Float:x=LWHordePos[h][0],Float:y=LWHordePos[h][1],Float:z=LWHordePos[h][2];
            if(dist>0.0){
                new Float:step=float(seconds)*6.0;
                if(step>dist)step=dist;
                x+=dx/dist*step;
                y+=dy/dist*step;
            }
            new Float:g;
            if(TerrainWalkable(x,y,g))z=g+0.9;
            format(q,sizeof q,"UPDATE lws_hordes SET x=%.4f,y=%.4f,z=%.4f WHERE id=%d;",x,y,z,h);
            if(!SQL(q))return Rollback();
            if(kills>=strength){
                phaseState=3;
                remaining=420;
            }
            else if(remaining<=0){
                phaseState=2;
                remaining=300;
                HordeWarn(h,"Орда у периметра. Защищай лагерь");
            }
        }
        else if(phaseState==2){
            if(kills>=strength){
                phaseState=3;
                remaining=420;
                format(q,sizeof q,"UPDATE lws_camps SET defense=MIN(100,defense+20),morale=MIN(100,morale+10) WHERE id=%d;",c);
                if(!SQL(q)||!LivingAddStock(c,7,2))return Rollback();
                HordeWarn(h,"Орда отбита. Припасы возвращены");
            }
            else {
                new damage=Difficulty==0?1:Difficulty==2?4:2;
                format(q,sizeof q,"SELECT count(*) FROM lws_residents WHERE camp=%d AND job=3;",c);
                if(LWMorale[c]>=20)damage-=Scalar(q);
                if(damage<0)damage=0;
                format(q,sizeof q,"UPDATE lws_camps SET defense=MAX(0,defense-%d) WHERE id=%d;",damage,c);
                if(!SQL(q) || !CampSiegeWear(c,damage))return Rollback();
                if(remaining<=0){
                    format(q,sizeof q,"SELECT defense FROM lws_camps WHERE id=%d;",c);
                    if(Scalar(q)<=0){
                        format(q,sizeof q,"UPDATE lws_stock SET qty=qty*4/5 WHERE camp=%d;",c);
                        if(!SQL(q))return Rollback();
                        format(q,sizeof q,"UPDATE lws_camps SET defense=30,morale=MAX(0,morale-20) WHERE id=%d;",c);
                        if(!SQL(q))return Rollback();
                        HordeWarn(h,"Орда прорвалась. Часть припасов потеряна");
                    }
                    else HordeWarn(h,"Лагерь выдержал осаду");
                    phaseState=3;
                    remaining=420;
                }
            }
        }
        else if(phaseState==3&&remaining<=0){
            phaseState=0;
            remaining=600;
            kills=0;
            epoch++;
        }
        format(q,sizeof q,"UPDATE lws_hordes SET state=%d,remaining=%d,target=%d,node=%d,epoch=%d,strength=%d,kills=%d WHERE id=%d;",phaseState,remaining,c,node,epoch,strength,kills,h);
        if(!SQL(q))return Rollback();
    }
    if(!SQL("COMMIT;"))return Rollback();
    if(!LoadCampSecurity()) return false;
    HordeRefresh();
    LivingRefresh();
    for(new h;h<3;h++)if(LWHordeState[h]>=0&&LWHordeState[h]<=2)HordeSpawn(h);
    return true;
}
