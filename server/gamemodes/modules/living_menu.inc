#define LW_INPUT_DIALOG 6310
stock LivingMenuCards(p,page) {
    new title[100],sub[80],action[80],q[500],c=LWCampChoice[p];
    if(c<0||c>2)c=0;
    switch(page) {
        case 23:{
            TerminalHeader(p,"LIVING WORLD / BUILD A FUTURE TOGETHER");
            TerminalCard(p,0,"SETTLEMENTS","STOCK / RESIDENTS / PROJECTS","lwpage:24");
            TerminalCard(p,1,"CAMPAIGN JOURNAL",LWStoryNames[LWStoryPhase],"lwpage:30");
            TerminalCard(p,2,"BUILDING RAIDS","HOSPITAL / STORE / DEPOT / BUNKER","lwpage:31");
            TerminalCard(p,3,"SURVIVOR TALENTS","MEDIC / MECHANIC / SCOUT / BUILDER","lwpage:33");
            TerminalCard(p,4,"MIGRATING HORDES","WARNINGS AND DEFENSE","lwpage:38");
            TerminalCard(p,5,"DISTRICTS","SECURE TERRITORY AND A HOME","page:19");
            TerminalCard(p,6,"RADIO CONTRACTS","FIND AND HELP SURVIVORS","page:17");
            TerminalCard(p,7,"EVACUATION","PREPARE TEAM EXTRACTION","page:18");
            if(LivingCanEdit(p))TerminalCard(p,8,"WORLD EDITOR","HOST ONLY / PERSISTENT CHANGES","lwpage:34");
            TerminalCard(p,9,"WORLD RULES","DIFFICULTY AND SURVIVAL","/world");
        }
        case 24:{
            TerminalHeader(p,"SETTLEMENTS / SELECT A COMMUNITY");
            for(new camp;camp<3;camp++){
                format(sub,sizeof sub,"TIER %d / DEFENSE %d / MORALE %d",LWTier[camp],LWDefense[camp],LWMorale[camp]);
                format(action,sizeof action,"lwcamp:%d",camp);
                TerminalCard(p,camp,CampNames[camp],sub,action);
            }
        }
        case 25:{
            format(title,sizeof title,"%s / TIER %d",CampNames[c],LWTier[c]);
            TerminalHeader(p,title);
            TerminalCard(p,0,"COMMUNITY STOCK","DONATE ITEMS / COUNTS ARE SHARED","lwpage:26");
            TerminalCard(p,1,"RESIDENTS","RECRUIT / ASSIGN / COLLECT TASKS","lwpage:27");
            format(sub,sizeof sub,"NEXT TIER / WOOD %d SCRAP %d PARTS %d",5*(LWTier[c]+1),4*(LWTier[c]+1),2*(LWTier[c]+1));
            TerminalCard(p,2,"START UPGRADE",sub,"lwupgrade");
            TerminalCard(p,3,"PROJECT STATUS","WORK ADVANCES WHILE CAMP IS OCCUPIED","lwproject");
            TerminalCard(p,4,"CAMP SERVICES","SUPPLIES / MEDIC / WORKSHOP","page:14");
            TerminalCard(p,5,"OTHER SETTLEMENTS","SELECT ANOTHER CAMP","lwpage:24");
        }
        case 26:{
            TerminalHeader(p,"COMMUNITY STOCK / SELECT AN ITEM TO DONATE");
            for(new item;item<12;item++){
                format(title,sizeof title,"%s",ItemNames[item]);
                for(new j;title[j];j++)if(title[j]>='a'&&title[j]<='z')title[j]-=32;
                format(sub,sizeof sub,"STOCK %d/500 / BAG %d",LivingStock(c,item),ItemQty(p,item));
                format(action,sizeof action,"lwdonate:%d",item);
                TerminalCard(p,item,title,sub,action);
            }
        }
        case 27:{
            TerminalHeader(p,"RESIDENTS / TASKS NEED FOOD AND WATER");
            format(q,sizeof q,"SELECT id,job,remaining,ready FROM lws_residents WHERE camp=%d ORDER BY id LIMIT 10;",c);
            new DBResult:r=DB_ExecuteQuery(Database,q);
            if(r){
                for(new row,n=DB_GetRowCount(r);row<n;row++){
                    format(title,sizeof title,"RESIDENT #%d",DB_GetFieldInt(r,0));
                    format(sub,sizeof sub,"JOB %d / %d SEC / %s",DB_GetFieldInt(r,1),DB_GetFieldInt(r,2),DB_GetFieldInt(r,3)?"READY":"WORKING OR IDLE");
                    format(action,sizeof action,"lwworker:%d",DB_GetFieldInt(r,0));
                    TerminalCard(p,row,title,sub,action);
                    DB_SelectNextRow(r);
                }
                DB_FreeResultSet(r);
            }
            TerminalCard(p,10,"WELCOME A SURVIVOR","2 FOOD + 2 WATER FROM STOCK","lwrecruit");
            TerminalCard(p,11,"BACK TO SETTLEMENT","PROJECTS AND STOCK","lwpage:25");
        }
        case 28:{
            TerminalHeader(p,"RESIDENT / ONE TASK AT A TIME");
            TerminalCard(p,0,"SCAVENGE","1 FOOD + 1 WATER / RETURNS SCRAP","lwjob:1");
            TerminalCard(p,1,"FARM","1 FOOD + 1 WATER / RETURNS FOOD","lwjob:2");
            TerminalCard(p,2,"GUARD","1 FOOD + 1 WATER / REPAIRS DEFENSE","lwjob:3");
            TerminalCard(p,3,"MEDICAL SUPPLIES","1 FOOD + 1 WATER / RETURNS BANDAGES","lwjob:4");
            TerminalCard(p,4,"COLLECT RESULT","COMPLETED TASK / CLAIM ONCE","lwcollect");
        }
        case 30:{
            format(title,sizeof title,"CAMPAIGN / CHAPTER %d OF 6",LWStoryPhase<6?LWStoryPhase+1:6);
            TerminalHeader(p,title);
            TabletObjective(p,sub,sizeof sub);
            TerminalCard(p,0,LWStoryNames[LWStoryPhase],sub,"track:objective");
            TerminalCard(p,1,"SETTLEMENTS","DEVELOP YOUR HOME","lwpage:24");
            TerminalCard(p,2,"BUNKER RAID","RECOVER INTEL AFTER SEARCHING ALL BOXES","lwraid:3");
            TerminalCard(p,3,"DISTRICTS","SECURE TWO STRONG DISTRICTS","page:19");
            TerminalCard(p,4,"START CONVOY","CHAPTER 5 / COMMERCE START POINT","lwconvoy");
            TerminalCard(p,5,"CONVOY ROUTE","MARK CURRENT WAYPOINT","lwconvoyroute");
            TerminalCard(p,6,"EVACUATION","FINISH THE TEAM CAMPAIGN","page:18");
        }
        case 31:{
            TerminalHeader(p,"BUILDING RAIDS / VISIT THE ENTRANCE");
            for(new site;site<4;site++){
                format(q,sizeof q,"SELECT remaining,cooldown FROM lws_raids WHERE id=%d;",site);
                new DBResult:r=DB_ExecuteQuery(Database,q);
                if(r){
                    format(sub,sizeof sub,"ACTIVE %d SEC / RESET %d SEC",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1));
                    DB_FreeResultSet(r);
                }
                format(action,sizeof action,"lwraid:%d",site);
                TerminalCard(p,site,LWRaidNames[site],sub,action);
            }
            if(RaidCurrent(p)>=0)TerminalCard(p,5,"LEAVE RAID","RETURN TO THE EXIT","lwraidexit");
        }
        case 32:{
            new site=LWChoice[p];
            if(site<0||site>=4)site=0;
            TerminalHeader(p,LWRaidNames[site]);
            TerminalCard(p,0,"MARK ENTRANCE","SHOW ON RADAR","lwraidroute");
            TerminalCard(p,1,"ENTER BUILDING","AT THE ENTRANCE / ON FOOT","lwraidenter");
            if(RaidCurrent(p)>=0){
                TerminalCard(p,2,"UNLOCK DOOR","ONE LOCKPICK / STAND AT THE DOOR","lwraidunlock");
                TerminalCard(p,3,"LEAVE BUILDING","STAND AT THE EXIT","lwraidexit");
            }
        }
        case 33:{
            TerminalHeader(p,"TALENTS / ONE POINT PER 100 TOTAL XP");
            new names[4][]={
                "MEDIC","MECHANIC","SCOUT","BUILDER"
            }
            ;
            for(new k;k<4;k++){
                format(sub,sizeof sub,"RANK %d/3 / UNLOCK AT A CAMP",LivingRank(p,k));
                format(action,sizeof action,"lwperk:%d",k);
                TerminalCard(p,k,names[k],sub,action);
            }
        }
        case 34:{
            TerminalHeader(p,"WORLD EDITOR / HOST RIGHTS REQUIRED");
            if(LivingCanEdit(p)){
                TerminalCard(p,0,"PLACE OBJECT","PREVIEW / MOVE / ROTATE / SAVE","lwpage:35");
                TerminalCard(p,1,"PLACE VEHICLE","UNOWNED / NORMAL KEY RULES","lwcar:400");
                TerminalCard(p,2,"PLACE MOTORBIKE","SANCHEZ / NORMAL KEY RULES","lwcar:468");
                TerminalCard(p,3,"PLACE VAN","BURRITO / NORMAL KEY RULES","lwcar:482");
                TerminalCard(p,4,"PLACE PLAYER REFUGE","SAFE BUBBLE / SPAWN OPTION","lwrefuge");
                TerminalCard(p,5,"PLACE INFECTED ZONE","50 METRE PRESSURE ZONE","lwzone");
                TerminalCard(p,6,"PLACED ENTITIES","REPOSITION OR REMOVE","lweditlist:0");
            }
        }
        case 35:{
            TerminalHeader(p,"OBJECT PALETTE / CHOOSE THEN USE THE GIZMO");
            if(LivingCanEdit(p))for(new k;k<12;k++){
                format(action,sizeof action,"lwprop:%d",k);
                TerminalCard(p,k,LWPaletteNames[k],"PREVIEW ONLY UNTIL YOU CLICK SAVE",action);
            }
        }
        case 36:{
            TerminalHeader(p,"WORLD EDITOR / PLACED ENTITIES");
            if(LivingCanEdit(p)){
                format(q,sizeof q,"SELECT id,kind,model,revision FROM lws_edits WHERE deleted=0 ORDER BY id DESC LIMIT 10 OFFSET %d;",LWOffset[p]);
                new DBResult:r=DB_ExecuteQuery(Database,q);
                if(r){
                    for(new row,n=DB_GetRowCount(r);row<n;row++){
                        format(title,sizeof title,"ENTITY #%d / TYPE %d",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1));
                        format(sub,sizeof sub,"MODEL %d / REVISION %d",DB_GetFieldInt(r,2),DB_GetFieldInt(r,3));
                        format(action,sizeof action,"lwedit:%d",DB_GetFieldInt(r,0));
                        TerminalCard(p,row,title,sub,action);
                        DB_SelectNextRow(r);
                    }
                    DB_FreeResultSet(r);
                }
                format(action,sizeof action,"lweditlist:%d",LWOffset[p]>9?LWOffset[p]-10:0);
                TerminalCard(p,10,"PREVIOUS","PREVIOUS TEN ENTITIES",action);
                format(action,sizeof action,"lweditlist:%d",LWOffset[p]+10);
                TerminalCard(p,11,"NEXT","NEXT TEN ENTITIES",action);
            }
        }
        case 37:{
            TerminalHeader(p,"EDIT ENTITY / CLAIMED CARS ARE PROTECTED");
            if(LivingCanEdit(p)){
                TerminalCard(p,0,"REPOSITION HERE","NON-VEHICLE ENTITIES / USE GIZMO","lweditmove");
                TerminalCard(p,1,"REMOVE","CONFIRM BEFORE APPLYING","lweditconfirm");
            }
        }
        case 38:{
            TerminalHeader(p,"HORDE MOVEMENTS / ACTIVE SERVER TIME");
            for(new h;h<3;h++){
                format(q,sizeof q,"SELECT state,remaining,strength,kills FROM lws_hordes WHERE id=%d;",h);
                new DBResult:r=DB_ExecuteQuery(Database,q);
                if(r){
                    format(title,sizeof title,"HORDE %d / STATE %d",h+1,DB_GetFieldInt(r,0));
                    format(sub,sizeof sub,"%d SEC / KILLS %d OF %d",DB_GetFieldInt(r,1),DB_GetFieldInt(r,3),DB_GetFieldInt(r,2));
                    DB_FreeResultSet(r);
                }
                format(action,sizeof action,"lwhorde:%d",h);
                TerminalCard(p,h,title,sub,action);
            }
            TerminalCard(p,4,"CAMP DEFENSE","ASSIGN GUARDS / REPAIR / DEVELOP","lwpage:24");
        }
        case 39:{
            TerminalHeader(p,"REMOVE WORLD ENTITY / CONFIRM");
            TerminalCard(p,0,"REMOVE ENTITY","ONLY THIS EDITOR ENTITY IS REMOVED","lweditdelete");
            TerminalCard(p,1,"CANCEL","RETURN WITHOUT CHANGES","lwpage:36");
        }
        case 40:{
            TerminalHeader(p,"RAID INTERACTION");
            new target=InteractionID[p];
            if(target==5)TerminalCard(p,0,"EXIT BUILDING","KEEP YOUR SUPPLIES","lwraidexit");
            else if(target==0){
                format(sub,sizeof sub,"COST 1 LOCKPICK / %d HELD",LockpickCount(p));
                TerminalCard(p,0,"UNLOCK DOOR",sub,"lwraidunlock");
            }
            else {
                format(action,sizeof action,"lwraidsearch:%d",target-1);
                TerminalCard(p,0,"SEARCH CONTAINER","STAY NEARBY / TAKES TIME",action);
            }
        }
        default:return 0;
    }
    return 1;
}
stock LivingMenuAction(p,const action[]) {
    if(!strfind(action,"lwpage:")){
        TerminalShow(p,strval(action[7]));
        return 1;
    }
    if(!strfind(action,"lwcamp:")){
        new c=strval(action[7]);
        if(c>=0&&c<3){
            LWCampChoice[p]=c;
            TerminalShow(p,25);
        }
        return 1;
    }
    new c=LWCampChoice[p];
    if(c<0||c>2)c=0;
    if(!strcmp(action,"lwupgrade")){
        TerminalClose(p);
        Message(p,LivingUpgrade(p,c));
        return 1;
    }
    if(!strcmp(action,"lwrecruit")){
        TerminalClose(p);
        Message(p,LivingRecruit(p,c));
        LivingResidentVisuals();
        return 1;
    }
    if(!strfind(action,"lwdonate:")){
        new item=strval(action[9]);
        if(item<0||item>=12)return 1;
        TerminalClose(p);
        LWInputKind[p]=1;
        LWInputItem[p]=item;
        ShowPlayerDialog(p,LW_INPUT_DIALOG,DIALOG_STYLE_INPUT,"COMMUNITY DONATION","Enter 1..20. Stock capacity is 500 per item.\nYour items are consumed only after a valid transfer.","DONATE","CANCEL");
        return 1;
    }
    if(!strfind(action,"lwworker:")){
        LWChoice[p]=strval(action[9]);
        TerminalShow(p,28);
        return 1;
    }
    if(!strfind(action,"lwjob:")){
        TerminalClose(p);
        Message(p,LivingAssign(p,LWChoice[p],strval(action[6])));
        LivingResidentVisuals();
        return 1;
    }
    if(!strcmp(action,"lwcollect")){
        TerminalClose(p);
        Message(p,LivingCollect(p,LWChoice[p]));
        LivingResidentVisuals();
        return 1;
    }
    if(!strcmp(action,"lwproject")){
        new q[240],text[180];
        format(q,sizeof q,"SELECT tier,project,remaining,defense,morale FROM lws_camps WHERE id=%d;",c);
        new DBResult:r=DB_ExecuteQuery(Database,q);
        if(r){
            format(text,sizeof text,"Tier: %d\nProject target: %d\nWork left: %d sec\nDefense: %d\nMorale: %d\nProjects pause when the camp is empty.",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1),DB_GetFieldInt(r,2),DB_GetFieldInt(r,3),DB_GetFieldInt(r,4));
            DB_FreeResultSet(r);
            TerminalClose(p);
            ShowPlayerDialog(p,HELP_PAGE_DIALOG,DIALOG_STYLE_MSGBOX,"SETTLEMENT",text,"CLOSE","");
        }
        return 1;
    }
    if(!strfind(action,"lwperk:")){
        TerminalClose(p);
        Message(p,LivingBuyPerk(p,strval(action[7])));
        return 1;
    }
    if(!strfind(action,"lwraid:")){
        new site=strval(action[7]);
        if(site>=0&&site<4){
            LWChoice[p]=site;
            TerminalShow(p,32);
        }
        return 1;
    }
    if(!strcmp(action,"lwraidroute")){
        new site=LWChoice[p];
        if(site>=0&&site<4){
            TerminalClose(p);
            SetPlayerCheckpoint(p,LWRaidEntry[site][0],LWRaidEntry[site][1],LWRaidEntry[site][2],4.0);
        }
        return 1;
    }
    if(!strcmp(action,"lwraidenter")){
        TerminalClose(p);
        Message(p,RaidEnter(p,LWChoice[p]));
        return 1;
    }
    if(!strcmp(action,"lwraidexit")){
        TerminalClose(p);
        Message(p,RaidExit(p));
        return 1;
    }
    if(!strcmp(action,"lwraidunlock")){
        TerminalClose(p);
        Message(p,RaidUnlock(p));
        return 1;
    }
    if(!strfind(action,"lwraidsearch:")){
        TerminalClose(p);
        Message(p,RaidStartSearch(p,strval(action[13])));
        return 1;
    }
    if(!strcmp(action,"lwobjective")){
        TerminalClose(p);
        HudNotice(p,LWStoryNames[LWStoryPhase],10);
        return 1;
    }
    if(!strcmp(action,"lwconvoy")){
        TerminalClose(p);
        Message(p,ConvoyStart(p));
        return 1;
    }
    if(!strcmp(action,"lwconvoyroute")){
        new route=Scalar("SELECT route FROM lws_convoy WHERE id=1;");
        TerminalClose(p);
        if(LWConvoyVehicle==INVALID_VEHICLE_ID)SetPlayerCheckpoint(p,1370.0,-1640.0,13.5,8.0);
        else if(route<3)SetPlayerCheckpoint(p,LWConvoyRoute[route][0],LWConvoyRoute[route][1],LWConvoyRoute[route][2],12.0);
        return 1;
    }
    if(!strfind(action,"lwhorde:")){
        new h=strval(action[8]);
        if(h>=0&&h<3){
            TerminalClose(p);
            SetPlayerCheckpoint(p,LWHordePos[h][0],LWHordePos[h][1],LWHordePos[h][2],20.0);
        }
        return 1;
    }
    if(!strfind(action,"lwprop:")){
        new k=strval(action[7]);
        if(k>=0&&k<12)Message(p,EditorPreview(p,0,LWPalette[k]));
        return 1;
    }
    if(!strfind(action,"lwcar:")){
        Message(p,EditorPreview(p,1,strval(action[6])));
        return 1;
    }
    if(!strcmp(action,"lwrefuge")){
        Message(p,EditorPreview(p,2,3243));
        return 1;
    }
    if(!strcmp(action,"lwzone")){
        Message(p,EditorPreview(p,3,0));
        return 1;
    }
    if(!strfind(action,"lweditlist:")){
        LWOffset[p]=strval(action[11]);
        if(LWOffset[p]<0||LWOffset[p]>10000)LWOffset[p]=0;
        TerminalShow(p,36);
        return 1;
    }
    if(!strfind(action,"lwedit:")){
        if(LivingCanEdit(p)){
            LWChoice[p]=strval(action[7]);
            new q[180];
            format(q,sizeof q,"SELECT revision FROM lws_edits WHERE id=%d AND deleted=0;",LWChoice[p]);
            LWPreviewRevision[p]=Scalar(q);
            TerminalShow(p,37);
        }
        return 1;
    }
    if(!strcmp(action,"lweditconfirm")){
        if(LivingCanEdit(p))TerminalShow(p,39);
        return 1;
    }
    if(!strcmp(action,"lweditdelete")){
        TerminalClose(p);
        Message(p,EditorDelete(p,LWChoice[p],LWPreviewRevision[p]));
        return 1;
    }
    if(!strcmp(action,"lweditmove")){
        if(!LivingCanEdit(p))return 1;
        new q[240];
        format(q,sizeof q,"SELECT kind,model,revision FROM lws_edits WHERE id=%d AND deleted=0;",LWChoice[p]);
        new DBResult:r=DB_ExecuteQuery(Database,q);
        if(r){
            if(DB_GetRowCount(r))Message(p,EditorPreview(p,DB_GetFieldInt(r,0),DB_GetFieldInt(r,1),LWChoice[p],DB_GetFieldInt(r,2)));
            DB_FreeResultSet(r);
        }
        return 1;
    }
    return 0;
}
stock LivingDialog(p,dialogid,response,const text[]) {
    if(dialogid!=LW_INPUT_DIALOG)return 0;
    new kind=LWInputKind[p];
    LWInputKind[p]=0;
    if(!kind||!response||!Auth[p]||!Spawned[p])return 1;
    if(strlen(text)<1||strlen(text)>2)return 1;
    for(new i;text[i];i++)if(text[i]<'0'||text[i]>'9')return 1;
    Message(p,LivingDonate(p,LWCampChoice[p],LWInputItem[p],strval(text)));
    return 1;
}
