// Native open.mp interface: no browser, CEF or command entry required.
#define TERMINAL_PARTS 104
#define TERMINAL_INPUT 6200
new PlayerText:TerminalDraw[MAX_PLAYERS][TERMINAL_PARTS];
new bool:TerminalOpen[MAX_PLAYERS];
new TerminalPage[MAX_PLAYERS],TerminalItem[MAX_PLAYERS],TerminalRows[MAX_PLAYERS];
new TerminalAction[MAX_PLAYERS][12][80],TerminalPrompt[MAX_PLAYERS][80];
new TerminalInputKind[MAX_PLAYERS],TerminalPeerAction[MAX_PLAYERS][24];
new TerminalPeerID[MAX_PLAYERS][12],TerminalPeerGen[MAX_PLAYERS][12];
#include "tablet.inc"
stock bool:IsTerminalOpen(playerid) {return TerminalOpen[playerid];}
stock TerminalClose(playerid,bool:cursor=true) {
    if(TerminalOpen[playerid]) {
        TerminalOpen[playerid]=false;
        for(new i;i<TERMINAL_PARTS;i++) if(IsValidPlayerTextDraw(playerid,TerminalDraw[playerid][i])) PlayerTextDrawDestroy(playerid,TerminalDraw[playerid][i]);
        if(cursor) CancelSelectTextDraw(playerid);
        if(HUDReady[playerid] && cursor) HudUpdate(playerid);
    }
    return 1;
}
stock TerminalCard(playerid,row,const title[],const subtitle[],const action[]) {
    if(row<0 || row>=12) return 0;
    new i=6+row*3,Float:x=52.0+float(row%3)*181.0,Float:y=122.0+float(row/3)*57.0, Float:width=172.0, Float:height=49.0;
    if(TerminalPage[playerid]==TABLET_MAP_PAGE) {
        x=321.0+float(row%2)*133.0;
        y=122.0+float(row/2)*56.0;
        width=126.0;
    }
    if(TerminalPage[playerid]==22) {
        x=159.0+float(row%2)*165.0;
        y=127.0+float(row/2)*52.0;
        width=158.0;
    }
    TerminalDraw[playerid][i]=HudSprite(playerid,x,y,width,height,0x253644FF);
    PlayerTextDrawSetSelectable(playerid,TerminalDraw[playerid][i],true);
    TerminalDraw[playerid][i+1]=HudLabel(playerid,x+9.0,y+7.0,title,0.22);
    TerminalDraw[playerid][i+2]=HudLabel(playerid,x+9.0,y+28.0,subtitle,0.15);
    PlayerTextDrawColour(playerid,TerminalDraw[playerid][i+2],0x9CB1BFFF);
    format(TerminalAction[playerid][row],80,"%s",action);
    if(row>=TerminalRows[playerid]) TerminalRows[playerid]=row+1;
    return 1;
}
stock TerminalRun(playerid,const action[]) {
    TerminalClose(playerid);
    if(!Healthy || !Auth[playerid] || !Spawned[playerid]) return 0;
    // Dispatch through the same state, distance, resource and rate checks as chat.
    new command[180];format(command,sizeof command,"%s",action);
    return OnPlayerCommandText(playerid,command);
}
stock TerminalHeader(playerid,const title[]) {
    TerminalClose(playerid,false);
    TerminalOpen[playerid]=true;
    if(HUDReady[playerid]) for(new i;i<HUD_PARTS;i++) PlayerTextDrawHide(playerid,SurvivalHUD[playerid][i]);
    TerminalRows[playerid]=0;
    TabletMarkerCount[playerid]=0;
    for(new i;i<12;i++) TerminalAction[playerid][i][0]=0;
    for(new i;i<TERMINAL_PARTS;i++) TerminalDraw[playerid][i]=INVALID_PLAYER_TEXT_DRAW;
    new bool:context=TerminalPage[playerid]==22;
    new Float:left=context?142.0:36.0,Float:width=context?356.0:568.0,Float:indent=left+17.0;
    TerminalDraw[playerid][0]=HudSprite(playerid,left,45.0,width,349.0,0x0D1723F2);
    TerminalDraw[playerid][1]=HudSprite(playerid,left,45.0,width,3.0,0xE7B870FF);
    TerminalDraw[playerid][2]=HudLabel(playerid,indent,59.0,context?"NEARBY ACTIONS":"ZOMBIE SURVIVAL  /  FIELD TABLET",0.27);
    TerminalDraw[playerid][3]=HudLabel(playerid,indent,101.0,title,0.22);
    new line[110];
    format(line,sizeof line,"FOOD %d   WATER %d   INF %d   CASH $%d",HudPercent(Hunger[playerid]),HudPercent(Thirst[playerid]),HudPercent(Infection[playerid]),Cash[playerid]);
    TerminalDraw[playerid][4]=HudLabel(playerid,indent,346.0,line,0.17);
    if(TerminalPage[playerid]!=22) {
        new const tabs[][]={"PACK","MAP","TEAM","VEHICLES","JOURNAL"};
        new const pages[]={1,TABLET_MAP_PAGE,6,3,30};
        for(new t;t<sizeof tabs;t++) {
            new Float:x=53.0+float(t)*109.0, i=45+2*t;
            TerminalDraw[playerid][i]=HudSprite(playerid,x,78.0,102.0,18.0,TerminalPage[playerid]==pages[t]?0x966032FF:0x233643FF);
            PlayerTextDrawSetSelectable(playerid,TerminalDraw[playerid][i],true);
            TerminalDraw[playerid][i+1]=HudLabel(playerid,x+6.0,80.0,tabs[t],0.17);
        }
    }
    TerminalDraw[playerid][5]=HudLabel(playerid,indent,366.0,"ESC - CLOSE",0.17);
    TerminalDraw[playerid][42]=HudSprite(playerid,context?296.0:418.0,362.0,80.0,23.0,0x35505BFF);
    PlayerTextDrawSetSelectable(playerid,TerminalDraw[playerid][42],true);
    TerminalDraw[playerid][43]=HudLabel(playerid,context?308.0:430.0,367.0,"HOME",0.23);
    TerminalDraw[playerid][44]=HudLabel(playerid,context?380.0:523.0,367.0,"CLOSE",0.23);
    PlayerTextDrawTextSize(playerid,TerminalDraw[playerid][44],context?490.0:592.0,15.0);
    PlayerTextDrawSetSelectable(playerid,TerminalDraw[playerid][44],true);
    return 1;
}
stock TerminalShow(playerid,page=0) {
    if(!Healthy || !Auth[playerid] || !Spawned[playerid]) return 0;
    if(WVehicle[playerid]) {ShowWorkshop(playerid);return 1;}
    EditorCancel(playerid);LWInputKind[playerid]=0;
    TerminalInputKind[playerid]=0;
    if(page==0) InteractionReset(playerid);
    TerminalPage[playerid]=page;
    switch(page) {
        case 0: {
            TerminalHeader(playerid,LWStoryNames[LWStoryPhase]);
            new objective[80];TabletObjective(playerid,objective,sizeof objective);
            TerminalCard(playerid,0,"TRACK OBJECTIVE",objective,"track:objective");
            TerminalCard(playerid,1,"CAMPAIGN JOURNAL","TEAM PROGRESS","page:30");
            TerminalCard(playerid,2,"TACTICAL MAP","CAMPS / RAIDS / CARS / HORDES","page:41");
            TerminalCard(playerid,3,"LIVING WORLD","SETTLEMENTS / EDITOR / TALENTS","lwpage:23");
            TerminalCard(playerid,4,"CAMP SERVICES","SUPPLIES / MEDIC / STORAGE","page:14");
            TerminalCard(playerid,5,"CRAFTING","TOOLS / KEYS / RECIPES","page:2");
            TerminalCard(playerid,6,"HEALTH","WOUNDS / TREATMENT","page:8");
            TerminalCard(playerid,7,"BUILD & POWER","BARRICADES / GENERATOR","page:7");
            TerminalCard(playerid,8,"MY GARAGE","OWNED CARS / RECOVERY","page:4");
            TerminalCard(playerid,9,"INTERFACE","HUD SIZE / NEEDS DISPLAY","page:42");
            TerminalCard(playerid,10,"SAVE NOW","YOUR WORLD ALSO AUTOSAVES","/save");
            TerminalCard(playerid,11,"SURVIVOR GUIDE","HELP / RULES / CONTROLS","/help");
        }
        case 1: {
            TerminalHeader(playerid,"BACKPACK / SELECT AN ITEM");
            for(new i;i<ITEMS;i++) {
                new title[32],sub[48],action[24];
                format(title,sizeof title,"%s",ItemNames[i]);for(new j;title[j];j++) if(title[j]>='a' && title[j]<='z') title[j]-=32;
                format(sub,sizeof sub,"CARRYING %d / USE OR TRANSFER",ItemQty(playerid,i));format(action,sizeof action,"item:%d",i);
                TerminalCard(playerid,i,title,sub,action);
            }
        }
        case 2: {
            TerminalHeader(playerid,"CRAFTING / COSTS CHECKED BEFORE CREATION");
            TerminalCard(playerid,0,"BANDAGE","2 CLOTH","/craft bandage");
            TerminalCard(playerid,1,"SPLINT","2 WOOD + 1 CLOTH","/craft splint");
            TerminalCard(playerid,2,"MOLOTOV","FUEL + CLOTH + WATER / BENCH","/craft molotov");
            TerminalCard(playerid,3,"BAT","3 WOOD + SCRAP / TOOLS / BENCH","/craft bat");
            TerminalCard(playerid,4,"LOCKPICK","2 SCRAP + PART / TOOLS / CAMP","/lockpick craft");
            TerminalCard(playerid,5,"VEHICLE KEY","NEARBY CAR / CLAIM REQUIREMENTS","/keycraft");
        }
        case 3: {
            TerminalHeader(playerid,"NEARBY VEHICLE / OWNERSHIP RULES APPLY");
            TerminalCard(playerid,0,"ENGINE","START OR STOP","/engine");
            TerminalCard(playerid,1,"LOCK","LOCK OR UNLOCK","/lock");
            TerminalCard(playerid,2,"REFUEL","USE FUEL FROM YOUR BAG","/refuel");
            TerminalCard(playerid,3,"REPAIR","TOOLS AND PARTS REQUIRED","/repair");
            TerminalCard(playerid,4,"TUNING","OPEN THE WORKSHOP","/tune");
            TerminalCard(playerid,5,"BREAK IN","LOCKPICK REQUIRED / NOT OWNERSHIP","/breakin");
            TerminalCard(playerid,6,"MAKE KEY","AFTER BREAK-IN / CLAIM CHECKS","/keycraft");
            TerminalCard(playerid,7,"REKEY LOCKS","REVOKE ALL OLD KEYS","/rekey");
            TerminalCard(playerid,8,"TRUNK","SELECT ITEMS IN BACKPACK","page:1");
            TerminalCard(playerid,9,"KEY HOLDERS","CHECK WHO HAS ACCESS","/keys");
            TerminalCard(playerid,10,"PARK IN GARAGE","OWN CAR / STOP / EXIT AT CAMP","/garage store");
            TerminalCard(playerid,11,"GIVE A KEY","SELECT A NEARBY TEAMMATE","peer:keys give");
        }
        case 4: {
            TerminalHeader(playerid,"MY GARAGE / SELECT A CAR");
            new q[300];format(q,sizeof q,"SELECT id,model,destroyed,COALESCE(parked,0) FROM vehicles LEFT JOIN vehicle_garage ON vehicle_garage.vehicle_id=id WHERE owner_id=%d ORDER BY id LIMIT 12;",Account[playerid]);
            new DBResult:r=DB_ExecuteQuery(Database,q);
            if(r) {
                for(new i,n=DB_GetRowCount(r);i<n;i++) {
                    new title[48],sub[64],action[32];format(title,sizeof title,"CAR #%d / MODEL %d",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1));
                    format(sub,sizeof sub,"%s",DB_GetFieldInt(r,2) ? "WRECK / RECOVERY AVAILABLE":DB_GetFieldInt(r,3) ? "PARKED / READY":"ACTIVE / LOCATE ON MAP");
                    format(action,sizeof action,"garage:%d",DB_GetFieldInt(r,0));TerminalCard(playerid,i,title,sub,action);DB_SelectNextRow(r);
                }
                DB_FreeResultSet(r);
            }
            if(!TerminalRows[playerid]) TerminalCard(playerid,0,"NO OWNED CARS","BREAK IN AND MAKE A KEY TO CLAIM","page:3");
        }
        case 5: {
            TerminalHeader(playerid,"MAP / PICK A DESTINATION");
            TerminalCard(playerid,0,"SAFE CAMPS","CHOOSE ONE OF THREE REFUGES","page:16");
            for(new s;s<10;s++) {
                new title[48],sub[48],action[24];format(title,sizeof title,"%s",SiteNames[s]);
                for(new j;title[j];j++) if(title[j]>='a' && title[j]<='z') title[j]-=32;
                format(sub,sizeof sub,"RISK %d / MARK ON RADAR",SiteRisk[s]);format(action,sizeof action,"site:%d",s);TerminalCard(playerid,s+1,title,sub,action);
            }
            TerminalCard(playerid,11,"SEARCH NEARBY","AT A LOOT LOCATION","/search");
        }
        case 6: {
            TerminalHeader(playerid,"TEAM / HELP EACH OTHER SURVIVE");
            TerminalCard(playerid,0,"REVIVE","SELECT A FALLEN TEAMMATE","peer:aid revive");
            TerminalCard(playerid,1,"BANDAGE TEAMMATE","SELECT A TEAMMATE","peer:aid bandage");
            TerminalCard(playerid,2,"CARRY","MOVE A FALLEN TEAMMATE","peer:aid carry");
            TerminalCard(playerid,3,"LOAD INTO CAR","PUT A FALLEN TEAMMATE IN A CAR","peer:aid load");
            TerminalCard(playerid,4,"PUT DOWN","STOP CARRYING","/aid drop");
            TerminalCard(playerid,5,"RADIO MESSAGE","TYPE A MESSAGE / NO COMMAND","input:radio");
            TerminalCard(playerid,6,"SURVIVOR","CHANGE ROLE AT CAMP","/role survivor");
            TerminalCard(playerid,7,"MEDIC","CHANGE ROLE AT CAMP","/role medic");
            TerminalCard(playerid,8,"MECHANIC","CHANGE ROLE AT CAMP","/role mechanic");
            TerminalCard(playerid,9,"SCOUT","CHANGE ROLE AT CAMP","/role scout");
        }
        case 7: {
            TerminalHeader(playerid,"BUILDING / RESOURCES AND LOCATION REQUIRED");
            TerminalCard(playerid,0,"WOOD BARRICADE","WOOD / BUILD AT SHELTER","/build wood");
            TerminalCard(playerid,1,"METAL BARRICADE","SCRAP / BUILD AT SHELTER","/build metal");
            TerminalCard(playerid,2,"GENERATOR","BUILD CAMP POWER","/generator build");
            TerminalCard(playerid,3,"FUEL GENERATOR","USE FUEL FROM BAG","/generator fuel");
            TerminalCard(playerid,4,"POWER SWITCH","TURN GENERATOR ON OR OFF","/generator toggle");
            TerminalCard(playerid,5,"WORKBENCH","UNLOCK WEAPON AND CAR WORK","/facility build bench");
            TerminalCard(playerid,6,"RAIN COLLECTOR","COLLECT WATER AT CAMP","/facility build water");
            TerminalCard(playerid,7,"CAMP STORAGE","MOVE ITEMS IN BACKPACK","page:1");
            TerminalCard(playerid,8,"GARDEN","BUILD A FOOD SOURCE","/facility build garden");TerminalCard(playerid,9,"TEND GARDEN","GROW FOOD AT CAMP","/facility tend");TerminalCard(playerid,10,"HARVEST GARDEN","COLLECT READY FOOD","/facility harvest garden");TerminalCard(playerid,11,"COLLECT WATER","HARVEST THE RAIN COLLECTOR","/facility harvest water");
        }
        case 8: {
            TerminalHeader(playerid,"HEALTH / USE YOUR OWN MEDICAL SUPPLIES");
            TerminalCard(playerid,0,"EAT","USE FOOD","/use food");TerminalCard(playerid,1,"DRINK","USE WATER","/use water");
            TerminalCard(playerid,2,"MEDKIT","RESTORE HEALTH","/use medkit");TerminalCard(playerid,3,"BANDAGE","STOP BLEEDING","/use bandage");
            TerminalCard(playerid,4,"SPLINT","TREAT FRACTURE","/use splint");TerminalCard(playerid,5,"VACCINE","TREAT INFECTION","/use vaccine");
            TerminalCard(playerid,6,"INJURIES","VIEW WOUNDS","/wounds");TerminalCard(playerid,7,"CAMP MEDIC","$50 / AT CAMP / NO INFECTION CURE","page:14");
            TerminalCard(playerid,8,"RESPAWN","DOWNED 15+ SEC / DEATH COSTS","confirm:giveup");
        }
        case 9: {
            TerminalHeader(playerid,"WORLD / PROGRESS AND LIVE EVENTS");
            TerminalCard(playerid,0,"DISTRICT","CONTROL AND HOME","page:19");TerminalCard(playerid,1,"RADIO JOBS","RELAY AND MISSIONS","page:17");
            TerminalCard(playerid,2,"EVACUATION","TEAM EXTRACTION","page:18");TerminalCard(playerid,3,"WORLD EVENT","CURRENT SUPPLY EVENT","/event");
            TerminalCard(playerid,4,"WORLD RULES","DIFFICULTY AND SURVIVAL","/world");TerminalCard(playerid,5,"DROP BACKPACK","PERSISTENT WORLD BAG","/dropbag");
            TerminalCard(playerid,6,"TRACES","RECENT WORLD TRACES","/traces");TerminalCard(playerid,7,"SKILLS","SURVIVOR PROGRESSION","/skills");
            TerminalCard(playerid,8,"CAR DEVELOPMENT","UPGRADES AND BATTERIES","page:21");TerminalCard(playerid,9,"CLAIM EVENT SUPPLIES","AT THE CURRENT EVENT LOCATION","/event claim");TerminalCard(playerid,10,"LURE","PLACE A NOISE LURE","/lure");TerminalCard(playerid,11,"CAMP ALARM","TOGGLE SHELTER ALARM","/alarm");
        }
        case 10: {
            new title[64];format(title,sizeof title,"BACKPACK / %s",ItemNames[TerminalItem[playerid]]);TerminalHeader(playerid,title);
            new action[80];format(action,sizeof action,"/use %s",ItemNames[TerminalItem[playerid]]);TerminalCard(playerid,0,"USE ONE","CONSUME ONE ITEM IF USABLE",action);
            TerminalCard(playerid,1,"STORE IN CAMP","CHOOSE QUANTITY / CAMP REQUIRED","quantity:stash put");
            TerminalCard(playerid,2,"TAKE FROM CAMP","CHOOSE QUANTITY / CAMP REQUIRED","quantity:stash take");
            TerminalCard(playerid,3,"PUT IN TRUNK","CHOOSE QUANTITY / VEHICLE ACCESS","quantity:trunk put");
            TerminalCard(playerid,4,"TAKE FROM TRUNK","CHOOSE QUANTITY / VEHICLE ACCESS","quantity:trunk take");
            TerminalCard(playerid,5,"BACK TO BAG","CHOOSE ANOTHER ITEM","page:1");
        }
        case 11: {
            TerminalHeader(playerid,"GARAGE / OWN CAR ACTIONS");
            new action[64];format(action,sizeof action,"/garage get %d",TerminalItem[playerid]);TerminalCard(playerid,0,"GET CAR","CAMP / FREE PARKING SPACE",action);
            format(action,sizeof action,"/garage locate %d",TerminalItem[playerid]);TerminalCard(playerid,1,"LOCATE","MARK CAR ON MAP",action);
            format(action,sizeof action,"/garage recover %d",TerminalItem[playerid]);format(TerminalPrompt[playerid],80,"%s",action);
            TerminalCard(playerid,2,"RECOVER WRECK","CONFIRM BEFORE SPENDING SUPPLIES","confirm:recover");TerminalCard(playerid,3,"BACK TO GARAGE","CHOOSE ANOTHER CAR","page:4");
        }
        case 12: {
            TerminalHeader(playerid,"SELECT A TEAMMATE / LIVE PLAYERS");
            new row;
            for(new p;p<MAX_PLAYERS && row<12;p++) if(p!=playerid && Auth[p] && Spawned[p] && !IsPlayerNPC(p)) {
                new name[MAX_PLAYER_NAME],title[48],action[80];GetPlayerName(p,name,sizeof name);format(title,sizeof title,"%s [%d]",name,p);
                format(action,sizeof action,"/%s %d",TerminalPeerAction[playerid],p);TerminalPeerID[playerid][row]=p;TerminalPeerGen[playerid][row]=Generation[p];TerminalCard(playerid,row++,title,"SERVER CHECKS DISTANCE AND ACCESS",action);
            }
            if(!row) TerminalCard(playerid,0,"NO TEAMMATES ONLINE","INVITE A FRIEND FROM THE LAUNCHER","page:6");
        }
        case 13: {
            TerminalHeader(playerid,"CONFIRM ACTION / NORMAL COSTS APPLY");
            TerminalCard(playerid,0,"CONFIRM","PERFORM THE SELECTED ACTION",TerminalPrompt[playerid]);TerminalCard(playerid,1,"CANCEL","RETURN WITHOUT CHANGES","page:0");
        }
        case 14: {
            TerminalHeader(playerid,"CAMP / SUPPLIES AND SERVICES");
            TerminalCard(playerid,0,"SUPPLY STORE","FOOD / WATER / MEDICINE / TOOLS","page:15");
            TerminalCard(playerid,1,"MEDIC - $50","HEALTH AND WOUNDS / NO INFECTION CURE","medic");
            TerminalCard(playerid,2,"SHARED STORAGE","SELECT AN ITEM TO PUT OR TAKE","page:1");
            TerminalCard(playerid,3,"BUILD & POWER","BARRICADES / WORKBENCH / GARDEN","page:7");
            TerminalCard(playerid,4,"CAR WORKSHOP","TUNING / POWER REQUIRED","/tune");
            TerminalCard(playerid,5,"OTHER CAMPS","MARK A ROUTE","page:16");
        }
        case 15: {
            TerminalHeader(playerid,"CAMP STORE / DISTANCE AND CASH CHECKED");
            TerminalCard(playerid,0,"FOOD / $25","RESTORE FOOD","/buy food");TerminalCard(playerid,1,"WATER / $10","RESTORE WATER","/buy water");
            TerminalCard(playerid,2,"MEDKIT / $50","HEAL YOURSELF","/buy medkit");TerminalCard(playerid,3,"BANDAGE / $20","STOP BLEEDING","/buy bandage");
            TerminalCard(playerid,4,"SPLINT / $30","TREAT FRACTURES","/buy splint");TerminalCard(playerid,5,"VACCINE / $120","TREAT INFECTION","/buy vaccine");
            TerminalCard(playerid,6,"FUEL / $40","POWER AND TRANSPORT","/buy fuel");TerminalCard(playerid,7,"TOOLS / $150","REPAIR AND CRAFTING","/buy tools");
        }
        case 16: {
            TerminalHeader(playerid,"SAFE CAMPS / SELECT A ROUTE");
            TerminalCard(playerid,0,"GROVE REFUGE","LOS SANTOS / SAFE CAMP","camp:0");TerminalCard(playerid,1,"ANGEL PINE","COUNTRYSIDE / SAFE CAMP","camp:1");TerminalCard(playerid,2,"VEGAS OUTPOST","LAS VENTURAS / SAFE CAMP","camp:2");
            TerminalCard(playerid,3,"CLEAR ROUTE","REMOVE CURRENT CHECKPOINT","/nav off");
        }
        case 17: {
            TerminalHeader(playerid,"RADIO / REPAIR THE NETWORK");
            TerminalCard(playerid,0,"STATUS","RELAY AND CURRENT MISSION","/radio");TerminalCard(playerid,1,"REPAIR RELAY","NEAR RELAY / PARTS REQUIRED","/radio repair");TerminalCard(playerid,2,"SEARCH FOR GROUP","AT THE RADIO SEARCH LOCATION","/radio search");TerminalCard(playerid,3,"DELIVER","COMPLETE YOUR CONTRACT","/radio deliver");TerminalCard(playerid,4,"MESSAGE TEAM","SEND A RADIO MESSAGE","input:radio");TerminalCard(playerid,5,"RETURN WITH GROUP","REPORT TO A SAFE SHELTER","/radio return");
        }
        case 18: {
            TerminalHeader(playerid,"EVACUATION / TEAM OBJECTIVE");
            TerminalCard(playerid,0,"STATUS","SHARED STOCK AND TIMER","/evac");TerminalCard(playerid,1,"ROUTE","MARK EVACUATION POINT","/nav evac");TerminalCard(playerid,2,"DONATE FOOD","CONTRIBUTE ONE FOOD","/evac donate food 1");TerminalCard(playerid,3,"DONATE WATER","CONTRIBUTE ONE WATER","/evac donate water 1");TerminalCard(playerid,4,"DONATE MEDKIT","CONTRIBUTE ONE MEDKIT","/evac donate medkit 1");TerminalCard(playerid,5,"DONATE FUEL","CONTRIBUTE ONE FUEL","/evac donate fuel 1");TerminalCard(playerid,6,"CALL EVAC","WHEN THE TEAM HAS SUPPLIES","/evac call");TerminalCard(playerid,7,"JOIN EVAC","JOIN THE ACTIVE RUN","/evac join");TerminalCard(playerid,8,"BOARD","BOARD AT THE EXTRACTION POINT","/evac board");
        }
        case 19: {
            TerminalHeader(playerid,"DISTRICTS / SECURE A HOME");
            for(new d;d<3;d++) {
                new title[48],sub[64],action[24];format(title,sizeof title,"DISTRICT %d",d);format(sub,sizeof sub,"THREAT %d / DEFENSE %d",DistrictThreat[d],DistrictDefense[d]);format(action,sizeof action,"district:%d",d);TerminalCard(playerid,d,title,sub,action);
            }
        }
        case 20: {
            TerminalHeader(playerid,"DISTRICT / ACTIONS REQUIRE PROXIMITY");
            new action[64];format(action,sizeof action,"/district claim %d",TerminalItem[playerid]);TerminalCard(playerid,0,"SECURE DISTRICT","CLEAR INFECTED / PARTS / FUEL / SCRAP",action);
            format(action,sizeof action,"/district defend %d",TerminalItem[playerid]);TerminalCard(playerid,1,"REINFORCE","WOOD AND SCRAP REQUIRED",action);
            format(action,sizeof action,"/district home %d",TerminalItem[playerid]);TerminalCard(playerid,2,"SET AS HOME","OVERRIDES RANDOM DEATH RESPAWN",action);
            format(action,sizeof action,"/district rest %d",TerminalItem[playerid]);TerminalCard(playerid,3,"REST","USE FOOD AND WATER TO HEAL",action);
        }
        case 21: {
            TerminalHeader(playerid,"VEHICLE DEVELOPMENT / SUPPLIES REQUIRED");
            TerminalCard(playerid,0,"CARGO RACK","UPGRADE STORAGE","/upgrade rack");TerminalCard(playerid,1,"RADIATOR","IMPROVE COOLING","/upgrade radiator");TerminalCard(playerid,2,"MUFFLER","REDUCE ENGINE NOISE","/upgrade muffler");TerminalCard(playerid,3,"CRAFT BATTERY","AT A POWERED WORKSHOP","/battery craft");TerminalCard(playerid,4,"CHARGE BATTERY","AT A POWERED WORKSHOP","/battery charge");TerminalCard(playerid,5,"INSTALL BATTERY","OWN OR KEYED CAR","/battery install");TerminalCard(playerid,6,"REMOVE BATTERY","TAKE FROM CAR","/battery remove");TerminalCard(playerid,7,"BATTERY STATUS","VIEW YOUR BATTERIES","/battery");
        }
        case 22:InteractionCards(playerid);
        case TABLET_MAP_PAGE:TabletMap(playerid);
        case TABLET_PREF_PAGE: {
            TerminalHeader(playerid,"INTERFACE / CHOOSE YOUR HUD");
            TerminalCard(playerid,0,"STANDARD HUD","NEEDS APPEAR WHEN LOW","hud-pref:0");
            TerminalCard(playerid,1,"LARGE HUD","LARGER LABELS / NEEDS WHEN LOW","hud-pref:1");
            TerminalCard(playerid,2,"FULL HUD","ALWAYS SHOW FOOD AND WATER","hud-pref:2");
            TerminalCard(playerid,3,"RUSSIAN MENU","CYRILLIC SA-MP DIALOG","hud-russian");
        }
        default:if(page>=23 && page<=40) LivingMenuCards(playerid,page);else return TerminalShow(playerid,0);
    }
    for(new i;i<TERMINAL_PARTS;i++) if(IsValidPlayerTextDraw(playerid,TerminalDraw[playerid][i])) PlayerTextDrawShow(playerid,TerminalDraw[playerid][i]);
    SelectTextDraw(playerid,0xE7B870FF);
    return 1;
}
stock TerminalChoose(playerid,row) {
    if(InteractionKind[playerid] && !InteractionValid(playerid)) {TerminalClose(playerid);InteractionReset(playerid);HudNotice(playerid,"TARGET MOVED OR CHANGED - PRESS ALT AGAIN");return 0;}
    if(!TerminalOpen[playerid] || row<0 || row>=TerminalRows[playerid] || !TerminalAction[playerid][row][0]) return 0;
    if(TerminalPage[playerid]==12 && TerminalAction[playerid][row][0]=='/') {
        new peer=TerminalPeerID[playerid][row];
        if(!Auth[peer] || !Spawned[peer] || Generation[peer]!=TerminalPeerGen[playerid][row]) {HudNotice(playerid,"TEAMMATE LEFT - SELECT AGAIN");return TerminalShow(playerid,12);}
    }
    new action[80];format(action,sizeof action,"%s",TerminalAction[playerid][row]);
    return TerminalDispatch(playerid,action);
}
stock TerminalDispatch(playerid,const action[]) {
    if(TabletAction(playerid,action) || LivingMenuAction(playerid,action)) return 1;
    if(!strfind(action,"page:")) return TerminalShow(playerid,strval(action[5]));
    if(!strfind(action,"item:")) {TerminalItem[playerid]=strval(action[5]);return TerminalShow(playerid,10);}
    if(!strfind(action,"garage:")) {TerminalItem[playerid]=strval(action[7]);return TerminalShow(playerid,11);}
    if(!strfind(action,"peer:")) {format(TerminalPeerAction[playerid],24,"%s",action[5]);return TerminalShow(playerid,12);}
    if(!strcmp(action,"medic")) {TerminalClose(playerid);if(!DownUntil[playerid] && Healthy) Message(playerid,CampTreatment(playerid));return 1;}
    if(!strfind(action,"district:")) {TerminalItem[playerid]=strval(action[9]);return TerminalShow(playerid,20);}
    if(!strfind(action,"camp:")) {
        new c=strval(action[5]);TerminalClose(playerid);if(c<0 || c>=CAMP_COUNT) return 0;
        SetPlayerCheckpoint(playerid,CampPos[c][0],CampPos[c][1],CampPos[c][2],5.0);HudNotice(playerid,"SAFE CAMP MARKED ON RADAR");return 1;
    }
    if(!strfind(action,"site:")) {
        new s=strval(action[5]);TerminalClose(playerid);if(s<0 || s>=10) return 0;
        SetPlayerCheckpoint(playerid,Sites[s][0],Sites[s][1],Sites[s][2],5.0);HudNotice(playerid,"EXPEDITION MARKED ON RADAR");return 1;
    }
    if(!strfind(action,"quantity:")) {
        format(TerminalPrompt[playerid],80,"/%s %s",action[9],ItemNames[TerminalItem[playerid]]);
        TerminalClose(playerid);TerminalInputKind[playerid]=2;
        return ShowPlayerDialog(playerid,TERMINAL_INPUT,DIALOG_STYLE_INPUT,"TRANSFER QUANTITY","{B5E6AC}How many items?\n{E8EEEF}Enter a whole number from 1 to 999.\nDistance, access and capacity are checked by the server.","TRANSFER","BACK");
    }
    if(!strcmp(action,"input:radio")) {
        TerminalClose(playerid);TerminalInputKind[playerid]=1;
        return ShowPlayerDialog(playerid,TERMINAL_INPUT,DIALOG_STYLE_INPUT,"TEAM RADIO","{B5E6AC}Message your team\n{E8EEEF}Local range 300m; repaired relay covers the whole map.","SEND","BACK");
    }
    if(!strfind(action,"confirm:")) {
        if(!strcmp(action,"confirm:giveup")) format(TerminalPrompt[playerid],80,"/giveup");
        return TerminalShow(playerid,13);
    }
    return TerminalRun(playerid,action);
}
stock TerminalResponse(playerid,dialogid,response,const inputtext[]) {
    if(dialogid!=TERMINAL_INPUT) return 0;
    new kind=TerminalInputKind[playerid];TerminalInputKind[playerid]=0;
    if(!kind || !Auth[playerid] || !Spawned[playerid] || !Healthy) return 1;
    if(!response) {TerminalShow(playerid);return 1;}
    new action[180];
    if(kind==1) {
        if(strlen(inputtext)<1 || strlen(inputtext)>100) return 1;
        format(action,sizeof action,"/r %s",inputtext);
    }
    else {
        if(strlen(inputtext)<1 || strlen(inputtext)>3) return 1;
        for(new i;inputtext[i];i++) if(inputtext[i]<'0' || inputtext[i]>'9') return 1;
        new qty=strval(inputtext);if(qty<1 || qty>999) return 1;
        format(action,sizeof action,"%s %d",TerminalPrompt[playerid],qty);
    }
    if(InteractionKind[playerid] && !InteractionValid(playerid)) {InteractionReset(playerid);return 1;}
    TerminalRun(playerid,action);return 1;
}
public OnPlayerClickPlayerTextDraw(playerid,PlayerText:playertextid) {
    if(!TerminalOpen[playerid]) return 1;
    if(playertextid==TerminalDraw[playerid][42]) return TerminalShow(playerid);
    if(playertextid==TerminalDraw[playerid][44]) return TerminalClose(playerid);
    new const pages[]={1,TABLET_MAP_PAGE,6,3,30};
    if(TerminalPage[playerid]!=22) for(new i;i<sizeof pages;i++) if(playertextid==TerminalDraw[playerid][45+2*i]) {InteractionReset(playerid);return TerminalShow(playerid,pages[i]);}
    if(TerminalPage[playerid]==TABLET_MAP_PAGE) {
        for(new i;i<TabletMarkerCount[playerid];i++) if(playertextid==TerminalDraw[playerid][TABLET_MAP_FIRST+i] && TabletMarkerAction[playerid][i][0]) {
            new action[32];format(action,sizeof action,"%s",TabletMarkerAction[playerid][i]);
            return TerminalDispatch(playerid,action);
        }
    }
    for(new row;row<TerminalRows[playerid];row++) if(playertextid==TerminalDraw[playerid][6+row*3]) return TerminalChoose(playerid,row);
    return 1;
}
public OnPlayerClickTextDraw(playerid,Text:clickedid) {
    if(clickedid==INVALID_TEXT_DRAW && TerminalOpen[playerid]) {TerminalClose(playerid,false);HudUpdate(playerid);}
    return 1;
}
