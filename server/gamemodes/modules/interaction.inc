// Context menus only: Alt never spends resources by itself.
stock InteractionReset(playerid) {
    InteractionKind[playerid]=0;
    InteractionID[playerid]=-1;
    InteractionStamp[playerid]=0;
}
stock bool:InteractionCandidate(playerid,Float:x,Float:y,Float:z,Float:range,&Float:best) {
    new Float:px,Float:py,Float:pz;
    GetPlayerPos(playerid,px,py,pz);
    new Float:d=(x-px)*(x-px)+(y-py)*(y-py)+(z-pz)*(z-pz);
    if(d>range*range || d>=best) return false;
    best=d;
    return true;
}
stock bool:InteractionPick(playerid,&kind,&id,&stamp) {
    kind=0;
    id=-1;
    stamp=0;
    if(Healthy && Auth[playerid] && Spawned[playerid] && !DownUntil[playerid] && RaidCurrent(playerid)>=0) {
        if(RaidInteract(playerid,id)) {kind=9;stamp=LWRaidCycle[playerid];return true;}
        return false;
    }
    if(!Healthy || !Auth[playerid] || !Spawned[playerid] || DownUntil[playerid] || GetPlayerVirtualWorld(playerid)!=0 || GetPlayerInterior(playerid)!=0) return false;
    if(GetPlayerState(playerid)==PLAYER_STATE_DRIVER || GetPlayerState(playerid)==PLAYER_STATE_PASSENGER) {
        new v=GetPlayerVehicleID(playerid);
        if(v>0 && v<MAX_VEHICLES && VehicleID[v] && !VDead[v]) {
            kind=3;
            id=v;
            stamp=VehicleID[v];
            return true;
        }
        return false;
    }
    if(GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT && !IsPlayerNPC(playerid)) return false;
    new Float:best=26.0,Float:x,Float:y,Float:z;
    // A fallen teammate takes priority over nearby scenery.
    for(new p;p<MAX_PLAYERS;p++) if(p!=playerid && Auth[p] && Spawned[p] && DownUntil[p]>gettime() && TeamNear(playerid,p,3.0)) {
        GetPlayerPos(p,x,y,z);
        if(InteractionCandidate(playerid,x,y,z,3.0,best)) {
            kind=1;
            id=p;
            stamp=Generation[p];
        }
    }
    if(kind==1) return true;
    for(new c;c<CAMP_COUNT;c++) for(new a;a<4;a++) if(IsValidActor(CampActors[c][a])) {
        GetActorPos(CampActors[c][a],x,y,z);
        if(InteractionCandidate(playerid,x,y,z,3.0,best)) {
            kind=2;
            id=c*4+a;
            stamp=0;
        }
    }
    new v=NearestVehicle(playerid);
    if(v!=INVALID_VEHICLE_ID && GetVehicleVirtualWorld(v)==0) {
        GetVehiclePos(v,x,y,z);
        if(InteractionCandidate(playerid,x,y,z,4.0,best)) {
            kind=3;
            id=v;
            stamp=VehicleID[v];
        }
    }
    for(new s;s<10;s++) if(InteractionCandidate(playerid,Sites[s][0],Sites[s][1],Sites[s][2],5.0,best)) {
        kind=4;
        id=s;
        stamp=0;
    }
    for(new c;c<CAMP_COUNT;c++) {
        if(IsValidObject(GeneratorObject[c])) {
            GetObjectPos(GeneratorObject[c],x,y,z);
            if(InteractionCandidate(playerid,x,y,z,3.0,best)) {
                kind=6;
                id=c;
                stamp=GeneratorObject[c];
            }
        }
        if(InteractionCandidate(playerid,CampPos[c][0]-8.0,CampPos[c][1]-8.0,CampPos[c][2],3.0,best)) {
            kind=7;
            id=c;
            stamp=0;
        }
        for(new k;k<3;k++) if(IsValidObject(FacilityObject[c][k])) {
            GetObjectPos(FacilityObject[c][k],x,y,z);
            if(InteractionCandidate(playerid,x,y,z,3.0,best)) {
                kind=8;
                id=c*3+k;
                stamp=FacilityObject[c][k];
            }
        }
    }
    new q[500];
    GetPlayerPos(playerid,x,y,z);
    format(q,sizeof q,"SELECT id,x,y,z FROM world_traces WHERE kind=0 AND claimed_by IS NULL AND expires>%d AND (x-(%.4f))*(x-(%.4f))+(y-(%.4f))*(y-(%.4f))+(z-(%.4f))*(z-(%.4f))<9 ORDER BY id DESC LIMIT 16;",gettime(),x,x,y,y,z,z);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(r) {
        for(new i,n=DB_GetRowCount(r);i<n;i++) {
            if(InteractionCandidate(playerid,DB_GetFieldFloat(r,1),DB_GetFieldFloat(r,2),DB_GetFieldFloat(r,3),3.0,best)) {
                kind=5;
                id=DB_GetFieldInt(r,0);
                stamp=id;
            }
            DB_SelectNextRow(r);
        }
        DB_FreeResultSet(r);
    }
    return kind!=0;
}
stock bool:InteractionValid(playerid) {
    new kind,id,stamp;
    return InteractionKind[playerid]!=0 && InteractionPick(playerid,kind,id,stamp) && kind==InteractionKind[playerid] && id==InteractionID[playerid] && stamp==InteractionStamp[playerid];
}
stock InteractionHint(playerid) {
    if(!HUDReady[playerid]) return 0;
    new kind,id,stamp,text[64];
    if(!InteractionPick(playerid,kind,id,stamp)) {
        PlayerTextDrawHide(playerid,SurvivalHUD[playerid][17]);
        return 0;
    }
    switch(kind) {
        case 1:format(text,sizeof text,"NEARBY: HELP FALLEN TEAMMATE");
        case 2:format(text,sizeof text,"NEARBY: %s",id%4==0 ? "CAMP TRADER":id%4==1 ? "CAMP MEDIC":id%4==2 ? "CAMP MECHANIC":"CAMP WATCH");
        case 3: {
            if(VLocked[id] && !HasCarKey(playerid,id)) format(text,sizeof text,"BREAK IN / 1 LOCKPICK (%d HELD)",LockpickCount(playerid));
            else format(text,sizeof text,"NEARBY: ENGINE / LOCK / TRUNK");
        }
        case 4:format(text,sizeof text,"NEARBY: SEARCH SUPPLIES");
        case 5:format(text,sizeof text,"NEARBY: PICK UP BACKPACK");
        case 6:format(text,sizeof text,"NEARBY: SERVICE GENERATOR");
        case 7:format(text,sizeof text,"NEARBY: OPEN CAMP STORAGE");
        case 9: {
            if(id==0) format(text,sizeof text,"UNLOCK DOOR / 1 LOCKPICK (%d HELD)",LockpickCount(playerid));
            else if(id==5) format(text,sizeof text,"NEARBY: EXIT BUILDING");
            else format(text,sizeof text,"NEARBY: SEARCH CONTAINER");
        }
        case 8:format(text,sizeof text,"NEARBY: %s",id%3==0 ? "RAIN COLLECTOR":id%3==1 ? "CAMP GARDEN":"WORKBENCH");
    }
    PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][17],text);
    PlayerTextDrawShow(playerid,SurvivalHUD[playerid][17]);
    return 1;
}
stock InteractionOpen(playerid) {
    if(WVehicle[playerid]) {
        ShowWorkshop(playerid);
        return 1;
    }
    new kind,id,stamp;
    if(!InteractionPick(playerid,kind,id,stamp)) {
        HudNotice(playerid,"NOTHING TO INTERACT WITH NEARBY");
        return 0;
    }
    InteractionKind[playerid]=kind;
    InteractionID[playerid]=id;
    InteractionStamp[playerid]=stamp;
    return TerminalShow(playerid,22);
}
stock InteractionCards(playerid) {
    if(!InteractionValid(playerid)) {
        TerminalHeader(playerid,"TARGET UNAVAILABLE / MOVE CLOSER");
        return 0;
    }
    new action[80],kind=InteractionKind[playerid],id=InteractionID[playerid];
    switch(kind) {
        case 1: {
            new name[MAX_PLAYER_NAME],title[64];GetPlayerName(id,name,sizeof name);format(title,sizeof title,"HELP %s [%d]",name,id);TerminalHeader(playerid,title);
            format(action,sizeof action,"/aid revive %d",id);
            TerminalCard(playerid,0,"REVIVE","MEDKIT REQUIRED",action);
            format(action,sizeof action,"/aid bandage %d",id);
            TerminalCard(playerid,1,"BANDAGE","BANDAGE REQUIRED",action);
            format(action,sizeof action,"/aid carry %d",id);
            TerminalCard(playerid,2,"CARRY","MOVE YOUR TEAMMATE",action);
            format(action,sizeof action,"/aid load %d",id);
            TerminalCard(playerid,3,"LOAD INTO VEHICLE","A SUITABLE CAR MUST BE NEARBY",action);
        }
        case 2: {
            TerminalHeader(playerid,"CAMP PERSONNEL / CHOOSE A SERVICE");
            switch(id%4) {
                case 0:TerminalCard(playerid,0,"BUY SUPPLIES","FOOD / WATER / MEDICINE / TOOLS","page:15");
                case 1:TerminalCard(playerid,0,"MEDIC - $50","HEALTH AND WOUNDS / NOT INFECTION","medic");
                case 2:{
                    TerminalCard(playerid,0,"TUNING","BRING YOUR CAR TO THE WORKSHOP","/tune");
                    TerminalCard(playerid,1,"KEYS AND REPAIR","TOOLS / KEYS / ACCESS REQUIRED","page:3");
                }
                case 3:TerminalCard(playerid,0,"CAMP ROUTES","FIND ANOTHER SAFE CAMP","page:16");
            }
            TerminalCard(playerid,3,"CAMP SERVICES","STORAGE AND BUILDING","page:14");
        }
        case 3: {
            TerminalHeader(playerid,VLocked[id] ? "LOCKED VEHICLE / CHECK KEYS OR PICK LOCK":"NEARBY VEHICLE / CHOOSE AN ACTION");
            TerminalCard(playerid,0,"ENGINE","START OR STOP / KEYS REQUIRED","/engine");
            TerminalCard(playerid,1,"LOCK OR UNLOCK","YOUR KEYS ARE REQUIRED","/lock");
            format(action,sizeof action,"COST 1 LOCKPICK / %d HELD",LockpickCount(playerid));
            TerminalCard(playerid,2,"BREAK IN",action,"/breakin");
            TerminalCard(playerid,3,"MAKE A KEY","CLAIM REQUIREMENTS APPLY","/keycraft");
            TerminalCard(playerid,4,"TRUNK","SELECT AN ITEM TO TRANSFER","page:1");
            TerminalCard(playerid,5,"REFUEL","USE FUEL FROM YOUR BAG","/refuel");
            TerminalCard(playerid,6,"REPAIR","TOOLS AND PARTS REQUIRED","/repair");
            TerminalCard(playerid,7,"TUNING","POWERED WORKSHOP REQUIRED","/tune");
        }
        case 4: {
            TerminalHeader(playerid,"SUPPLY SITE / SEARCH THE AREA");
            TerminalCard(playerid,0,"SEARCH","TAKES TIME / WATCH FOR INFECTED","/search");
            TerminalCard(playerid,1,"OTHER EXPEDITIONS","CHOOSE A ROUTE","page:5");
            for(new site;site<4;site++) if(IsPlayerInRangeOfPoint(playerid,5.0,LWRaidEntry[site][0],LWRaidEntry[site][1],LWRaidEntry[site][2])) {
                format(action,sizeof action,"lwraid:%d",site);
                TerminalCard(playerid,2,"RAID ENTRANCE",LWRaidNames[site],action);
                break;
            }
        }
        case 5: {
            TerminalHeader(playerid,"DROPPED BACKPACK / CAPACITY CHECKED");
            format(action,sizeof action,"/trace take %d",id);
            TerminalCard(playerid,0,"PICK UP CONTENTS","NO AUTOMATIC SPENDING / BAG LIMITS",action);
        }
        case 6: {
            TerminalHeader(playerid,"GENERATOR / CAMP POWER");
            TerminalCard(playerid,0,"POWER SWITCH","TURN ON OR OFF","/generator toggle");
            TerminalCard(playerid,1,"ADD FUEL","CONSUME FUEL AFTER CHOOSING","/generator fuel");
        }
        case 7: {
            TerminalHeader(playerid,"SHARED CAMP STORAGE");
            TerminalCard(playerid,0,"OPEN STORAGE","SELECT ITEM AND QUANTITY","page:1");
        }
        case 9:LivingMenuCards(playerid,40);
        case 8: {
            TerminalHeader(playerid,"CAMP FACILITY / RESOURCES CHECKED");
            if(id%3==0) TerminalCard(playerid,0,"COLLECT WATER","WHEN THE COLLECTOR IS READY","/facility harvest water");
            else if(id%3==1) {
                TerminalCard(playerid,0,"TEND GARDEN","USE SUPPLIES TO GROW FOOD","/facility tend");
                TerminalCard(playerid,1,"HARVEST FOOD","WHEN THE CROP IS READY","/facility harvest garden");
            }
            else {
                TerminalCard(playerid,0,"CRAFTING","VIEW RECIPES AND COSTS","page:2");
                TerminalCard(playerid,1,"VEHICLE UPGRADES","BATTERIES AND COMPONENTS","page:21");
            }
        }
    }
    return 1;
}
