stock bool:Token(const line[],&index,out[],size) {
    while(line[index] && line[index]<=32) index++;
    new n;
    while(line[index] && line[index]>32) { if(n<size-1) out[n++]=line[index]; index++; }
    out[n]=0; return n>0;
}
stock FindItem(const name[]) { for(new i;i<ITEMS;i++) if(!strcmp(name,ItemNames[i],true)) return i; return -1; }
stock Message(playerid,bool:ok) { return SendClientMessage(playerid,ok ? COLOR:BAD,ok ? "Done. Committed to SQLite.":"Cannot do this: check distance, access, capacity and resources."); }
public OnPlayerCommandText(playerid,cmdtext[]) {
    if(!Healthy || !Auth[playerid] || !Spawned[playerid]) return 1;
    new index,cmd[32],a[32],b[32],c[32];
    Token(cmdtext,index,cmd,sizeof cmd); Token(cmdtext,index,a,sizeof a); Token(cmdtext,index,b,sizeof b); Token(cmdtext,index,c,sizeof c);
    if(!strcmp(cmd,"/help",true)) {
        SendClientMessage(playerid,COLOR,"/bag /buy item /use item /craft recipe /recipes /skills /wounds /save /stats /search /sites /trunk put|take item count /stash put|take item count");
        SendClientMessage(playerid,COLOR,"/claimcar /lock /engine /refuel /repair /car /build wood|metal /generator build|fuel|toggle"); return 1;
    }
    if(!strcmp(cmd,"/skills",true)) { ShowSkills(playerid); return 1; }
    if(!strcmp(cmd,"/wounds",true)) { ShowWounds(playerid); return 1; }
    if(!strcmp(cmd,"/recipes",true)) { SendClientMessage(playerid,COLOR,"bandage: cloth 2 | splint: wood 2 + cloth 1 | molotov: fuel + cloth + water | bat: wood 3 + scrap 1; tools. Weapons require powered base."); return 1; }
    if(!strcmp(cmd,"/craft",true)) {
        new recipe=FindRecipe(a);
        if(GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || (recipe>=2 && !PoweredWorkshop(playerid))) { Message(playerid,false); return 1; }
        Message(playerid,Craft(playerid,recipe)); return 1;
    }
    if(!strcmp(cmd,"/save",true)) {
        new bool:ok=SavePlayer(playerid);
        if(ok && LastVehicle[playerid]>0 && VehicleID[LastVehicle[playerid]]) ok=SaveVehicle(LastVehicle[playerid]);
        Message(playerid,ok); return 1;
    }
    if(!strcmp(cmd,"/stats",true)) { new msg[160]; format(msg,sizeof msg,"Account #%d | health %.1f | food %.1f | water %.1f | infection %.1f | $%d | revision %d",Account[playerid],HP[playerid],Hunger[playerid],Thirst[playerid],Infection[playerid],Cash[playerid],Revision[playerid]); SendClientMessage(playerid,COLOR,msg); return 1; }
    if(!strcmp(cmd,"/bag",true)) {
        new msg[80];
        for(new i;i<ITEMS;i++) {
            format(msg,sizeof msg,"%s: %d",ItemNames[i],ItemQty(playerid,i));
            SendClientMessage(playerid,COLOR,msg);
        }
        return 1;
    }
    if(!strcmp(cmd,"/buy",true)) { Message(playerid,NearBase(playerid)>0 && Buy(playerid,FindItem(a))); return 1; }
    if(!strcmp(cmd,"/use",true)) { Message(playerid,Consume(playerid,FindItem(a))); return 1; }
    if(!strcmp(cmd,"/trunk",true) || !strcmp(cmd,"/stash",true)) {
        new bool:vehicle=!strcmp(cmd,"/trunk",true),target=vehicle ? NearestVehicle(playerid):NearBase(playerid);
        if((vehicle && target!=INVALID_VEHICLE_ID && VLocked[target] && VOwner[target]!=Account[playerid])) { Message(playerid,false); return 1; }
        if((vehicle && target!=INVALID_VEHICLE_ID) || (!vehicle && target>0)) {
            if(!a[0] || !strcmp(a,"list",true)) {
                new q[240];
                if(vehicle) format(q,sizeof q,"SELECT item,qty FROM vehicle_cargo WHERE vehicle_id=%d AND qty>0;",VehicleID[target]);
                else format(q,sizeof q,"SELECT item,qty FROM base_cargo WHERE base_id=%d AND qty>0;",target);
                new DBResult:r=DB_ExecuteQuery(Database,q);
                for(new i,n=DB_GetRowCount(r);i<n;i++) { new msg[80]; format(msg,sizeof msg,"%s: %d",ItemNames[DB_GetFieldInt(r,0)],DB_GetFieldInt(r,1)); SendClientMessage(playerid,COLOR,msg); DB_SelectNextRow(r); }
                DB_FreeResultSet(r); return 1;
            }
        }
        if((vehicle && target==INVALID_VEHICLE_ID) || (!vehicle && target==0) || (strcmp(a,"put",true) && strcmp(a,"take",true))) { Message(playerid,false); return 1; }
        Message(playerid,Transfer(playerid,vehicle,target,FindItem(b),strval(c),!strcmp(a,"take",true))); return 1;
    }
    if(!strcmp(cmd,"/claimcar",true) || !strcmp(cmd,"/lock",true) || !strcmp(cmd,"/refuel",true) || !strcmp(cmd,"/repair",true)) {
        new v=NearestVehicle(playerid);
        if(!strcmp(cmd,"/repair",true)) { Message(playerid,PrepareRepair(playerid,v)); return 1; }
        Message(playerid,VehicleAction(playerid,v,!strcmp(cmd,"/claimcar",true) ? "claim":!strcmp(cmd,"/lock",true) ? "lock":!strcmp(cmd,"/refuel",true) ? "refuel":"repair")); return 1;
    }
    if(!strcmp(cmd,"/car",true)) {
        new v=NearestVehicle(playerid);
        if(v!=INVALID_VEHICLE_ID) { new msg[180]; format(msg,sizeof msg,"Persistent car #%d | owner #%d | cargo %d | fuel %.1f | engine %.1f | battery %.1f | locked %d",VehicleID[v],VOwner[v],Capacity(VModel[v]),VFuel[v],VEngine[v],VBattery[v],_:VLocked[v]); SendClientMessage(playerid,COLOR,msg); }
        return 1;
    }
    if(!strcmp(cmd,"/engine",true)) {
        if(GetPlayerState(playerid)==PLAYER_STATE_DRIVER) {
            new v=GetPlayerVehicleID(playerid);
            if(VehicleID[v] && VFuel[v]>0.0 && VEngine[v]>0.0 && VBattery[v]>0.0 && (!VLocked[v] || VOwner[v]==Account[playerid])) {
                new engine,lights,alarm,doors,bonnet,boot,objective; GetVehicleParamsEx(v,engine,lights,alarm,doors,bonnet,boot,objective);
                SetVehicleParamsEx(v,engine==1 ? 0:1,lights,alarm,doors,bonnet,boot,objective);
            }
        } return 1;
    }
    if(!strcmp(cmd,"/build",true)) { Message(playerid,(!strcmp(a,"wood",true) || !strcmp(a,"metal",true)) && Build(playerid,!strcmp(a,"metal",true))); return 1; }
    if(!strcmp(cmd,"/generator",true)) { Message(playerid,GeneratorAction(playerid,a)); return 1; }
    if(!strcmp(cmd,"/search",true)) {
        if(GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT) return 1;
        for(new s;s<10;s++) if(IsPlayerInRangeOfPoint(playerid,6.0,Sites[s][0],Sites[s][1],Sites[s][2])) {
            Search[playerid]=s; SearchStarted[playerid]=gettime(); SendClientMessage(playerid,COLOR,"Searching for 5 seconds. Stay here; moving or damage cancels."); return 1;
        }
        SendClientMessage(playerid,COLOR,"No supply site nearby. /sites lists coordinates."); return 1;
    }
    if(!strcmp(cmd,"/sites",true)) {
        for(new s;s<10;s++) {
            new msg[96];
            format(msg,sizeof msg,"Site %d: %.0f %.0f %.1f",s,Sites[s][0],Sites[s][1],Sites[s][2]);
            SendClientMessage(playerid,COLOR,msg);
        }
        return 1;
    }
    SendClientMessage(playerid,COLOR,"Unknown command. /help"); return 1;
}
