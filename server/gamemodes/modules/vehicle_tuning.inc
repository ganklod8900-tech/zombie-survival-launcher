#define TUNE_FIELDS 9
#define TUNE_MENU 210
#define TUNE_COLOURS 211
#define TUNE_PAINT 212
#define TUNE_PARTS 213
#define TUNE_STATS 214
#define TUNE_CONFIRM 215
new VTune[MAX_VEHICLES][TUNE_FIELDS],VParts[MAX_VEHICLES][17];
new Float:VOdometer[MAX_VEHICLES],Float:VLastPos[MAX_VEHICLES][3],Float:VLastHealth[MAX_VEHICLES];
new WBase[MAX_PLAYERS];
new WVehicle[MAX_PLAYERS],WStable[MAX_PLAYERS],WRevision[MAX_PLAYERS],WClone[MAX_PLAYERS],WBefore[MAX_PLAYERS],WUntil[MAX_PLAYERS];
new WValues[MAX_PLAYERS][TUNE_FIELDS],WParts[MAX_PLAYERS][17],WCatalog[MAX_PLAYERS][194],WCatalogCount[MAX_PLAYERS];
new Float:WPos[MAX_PLAYERS][4];
new bool:HandlingAssist=true;
new const TunePartNames[17][]={"Спойлер","Капот","Крыша","Sideskirts","Lights","Нитро","Выхлоп","Колёса","Аудиосистема","Гидравлика","Передний бампер","Задний бампер","Правый воздухозаборник","Левый воздухозаборник","Передняя защитная дуга","Задняя защитная дуга","Accessory"};
stock VehicleInWorkshop(v) {
    for(new p;p<MAX_PLAYERS;p++) if(WVehicle[p]==v && v>0) return 1;
    return 0;
}
stock SupportedTuneModel(model) {
    // Land vehicles with four wheels; aircraft, boats, trains and bikes excluded.
    switch(model) {
        case 400..416,418..424,426..429,431,433,434,436..440,442..445,451,455,456,458,459,466,467,470,474,475,477..480,482,483,485,486,489..492,494..496,498..500,502..508,514..518,524..529,531..536,540..547,549..552,554..562,565..568,573..576,578,579,580,582,583,585,587..589,596..605,609:return 1;
    }
    return 0;
}
stock ValidPaint(model,paint) {
    if(paint==3) return 1;
    switch(model) {
        case 483,534,535,536,558,559,560,561,562,565,567,575,576:return paint>=0 && paint<=2;
    }
    return 0;
}
stock bool:LoadCarTuning(v) {
    new q[350];
    format(q,sizeof q,"INSERT OR IGNORE INTO vehicle_tuning(vehicle_id) VALUES(%d);",VehicleID[v]);
    if(!SQL(q)) return false;
    format(q,sizeof q,"SELECT colour1,colour2,paintjob,engine,brakes,grip,tank,navigation,odometer FROM vehicle_tuning WHERE vehicle_id=%d;",VehicleID[v]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || DB_GetRowCount(r)!=1) {
        if(r) DB_FreeResultSet(r);
        return false;
    }
    for(new i;i<8;i++) VTune[v][i]=DB_GetFieldInt(r,i);
    VTune[v][8]=VArmour[v];
    VOdometer[v]=DB_GetFieldFloat(r,8);
    DB_FreeResultSet(r);
    for(new i;i<17;i++) VParts[v][i]=0;
    format(q,sizeof q,"SELECT slot,component FROM vehicle_components WHERE vehicle_id=%d;",VehicleID[v]);
    r=DB_ExecuteQuery(Database,q);
    if(!r) return false;
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new slot=DB_GetFieldInt(r,0),part=DB_GetFieldInt(r,1);
        if(VehicleCanHaveComponent(VModel[v],part) && _:GetVehicleComponentType(part)==slot) VParts[v][slot]=part;
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    GetVehiclePos(v,VLastPos[v][0],VLastPos[v][1],VLastPos[v][2]);
    VLastHealth[v]=VHealth[v];
    return true;
}
stock ApplyTuneValues(v,const values[],const parts[]) {
    ChangeVehicleColours(v,values[0],values[1]);
    ChangeVehiclePaintjob(v,values[2]);
    for(new s;s<17;s++) {
        new old=GetVehicleComponentInSlot(v,CARMODTYPE:s);
        if(old>0 && old!=parts[s]) RemoveVehicleComponent(v,old);
    }
    for(new s;s<17;s++) if(parts[s] && VehicleCanHaveComponent(GetVehicleModel(v),parts[s])) AddVehicleComponent(v,parts[s]);
}
stock ApplySavedTuning(v) {
    if(v>0 && v<MAX_VEHICLES && VehicleID[v] && IsValidVehicle(v)) ApplyTuneValues(v,VTune[v],VParts[v]);
}
stock bool:LoadAllTuning() {
    HandlingAssist=Scalar("SELECT CAST(value AS INTEGER) FROM world_state WHERE key='tuning_assist';")!=0;
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v]) {
        if(!LoadCarTuning(v)) return false;
        ApplySavedTuning(v);
    }
    return true;
}
stock bool:ValidTuneDraft(v,const values[],const parts[]) {
    if(!SupportedTuneModel(VModel[v]) || values[0]<0 || values[0]>255 || values[1]<0 || values[1]>255 || !ValidPaint(VModel[v],values[2])) return false;
    for(new i=3;i<TUNE_FIELDS;i++) if(values[i]<0 || values[i]>(i==7 ? 1:3)) return false;
    for(new s;s<17;s++) if(parts[s] && (parts[s]<1000 || parts[s]>1193 || !VehicleCanHaveComponent(VModel[v],parts[s]) || _:GetVehicleComponentType(parts[s])!=s)) return false;
    return true;
}
stock TuneCost(v,const values[],const parts[]) {
    new cost;
    if(values[0]!=VTune[v][0] || values[1]!=VTune[v][1]) cost+=50;
    if(values[2]!=VTune[v][2] && values[2]!=3) cost+=100;
    new prices[TUNE_FIELDS]={
        0,0,0,250,150,150,200,100,300
    }
    ;
    for(new i=3;i<TUNE_FIELDS;i++) if(values[i]>VTune[v][i]) cost+=(values[i]-VTune[v][i])*prices[i];
    for(new s;s<17;s++) if(parts[s] && parts[s]!=VParts[v][s]) cost+=150;
    return cost;
}
stock WorkshopPower(base) {
    if(base<1 || base>3 || !BlackoutLine(base-1,4)) return 0;
    new q[350];format(q,sizeof q,"SELECT count(*) FROM bases WHERE id=%d AND generator=1 AND power=1 AND fuel>0 AND EXISTS(SELECT 1 FROM facilities WHERE base_id=%d AND kind=2);",base,base);return Scalar(q);
}
stock bool:CommitTuning(playerid,v,const values[],const parts[],revision,bool:checkPlace=true,bool:testDraft=false) {
    if(!CarStopped(v) || !ValidTuneDraft(v,values,parts) || !FieldCanManage(playerid,v) || VRevision[v]!=revision || DownUntil[playerid] || (checkPlace && (!WVehicle[playerid] || WVehicle[playerid]!=v || WStable[playerid]!=VehicleID[v] || WUntil[playerid]<gettime())) || !BeginPlayer(playerid)) return false;
    if(checkPlace && (GridOff || !WorkshopPower(WBase[playerid]))) return Rollback();
    new cost=TuneCost(v,values,parts);
    if(Cash[playerid]<cost || !SnapshotVehicle(v)) return Rollback();
    new q[700];
    format(q,sizeof q,"UPDATE characters SET cash=cash-%d WHERE account_id=%d AND cash>=%d;",cost,Account[playerid],cost);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    format(q,sizeof q,"UPDATE vehicle_tuning SET colour1=%d,colour2=%d,paintjob=%d,engine=%d,brakes=%d,grip=%d,tank=%d,navigation=%d WHERE vehicle_id=%d;",values[0],values[1],values[2],values[3],values[4],values[5],values[6],values[7],VehicleID[v]);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE vehicles SET armour_level=%d WHERE id=%d;",values[8],VehicleID[v]);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"DELETE FROM vehicle_components WHERE vehicle_id=%d;",VehicleID[v]);
    if(!SQL(q)) return Rollback();
    for(new s;s<17;s++) if(parts[s]) {
        format(q,sizeof q,"INSERT INTO vehicle_components VALUES(%d,%d,%d);",VehicleID[v],s,parts[s]);
        if(!SQL(q)) return Rollback();
    }
    if((checkPlace || testDraft) && !ModStageDraft(playerid,v)) return Rollback();
    new details[100];
    format(details,sizeof details,"vehicle=%d;cost=%d",VehicleID[v],cost);
    if(!CommitPlayer(playerid,"tuning_purchase",details)) return Rollback();
    VRevision[v]++;
    Cash[playerid]-=cost;
    VArmour[v]=values[8];
    for(new i;i<TUNE_FIELDS;i++) VTune[v][i]=values[i];
    for(new s;s<17;s++) VParts[v][s]=parts[s];
    if(!ModLoad(v)) {FailClosed("tuning modules");return false;}
    ApplySavedTuning(v);
    if(Spawned[playerid]) GivePlayerMoney(playerid,-cost);
    return true;
}
#define WORK_DECOR 12
new WorkshopDecor[MAX_PLAYERS][WORK_DECOR],WorkshopDecorCount[MAX_PLAYERS];

stock ClearWorkshopDecor(p) {
    for(new i;i<WorkshopDecorCount[p];i++) if(IsValidPlayerObject(p,WorkshopDecor[p][i])) DestroyPlayerObject(p,WorkshopDecor[p][i]);
    WorkshopDecorCount[p]=0;
}
stock BuildWorkshopDecor(p,Float:x,Float:y,Float:z) {
    ClearWorkshopDecor(p);
    new const models[]={937,964,2040,1370,1421,3785,3785,1459,1271};
    new const Float:offsets[][4]={{4.9,-5.8,-0.2,90.0},{3.2,-7.5,-0.6,0.0},{1.0,-8.5,-0.2,90.0},
        {-9.7,-4.7,0.0,0.0},{-9.3,-6.8,-0.1,90.0},{0.0,-1.0,3.3,90.0},{-6.2,-1.0,3.3,90.0},
        {-4.0,-8.5,-0.25,0.0},{-7.0,-8.1,-0.48,0.0}};
    for(new i;i<sizeof models;i++) {
        new object=CreatePlayerObject(p,models[i],x+offsets[i][0],y+offsets[i][1],z+offsets[i][2],0.0,0.0,offsets[i][3],95.0);
        if(IsValidPlayerObject(p,object)) WorkshopDecor[p][WorkshopDecorCount[p]++]=object;
    }
}
stock CancelWorkshop(playerid,bool:restore=true) {
    if(!WVehicle[playerid]) return 0;
    ClearWorkshopDecor(playerid);
    new clone=WClone[playerid],before=WBefore[playerid];
    WBefore[playerid]=INVALID_VEHICLE_ID;
    WVehicle[playerid]=0;
    WClone[playerid]=INVALID_VEHICLE_ID;
    LastVehicle[playerid]=0;
    if(IsPlayerConnected(playerid) && restore) {
        RemovePlayerFromVehicle(playerid);
        SetPlayerVirtualWorld(playerid,0);
        SetPlayerInterior(playerid,0);
        SetPlayerPos(playerid,WPos[playerid][0],WPos[playerid][1],WPos[playerid][2]);
        SetPlayerFacingAngle(playerid,WPos[playerid][3]);
        TogglePlayerControllable(playerid,true);
        SetCameraBehindPlayer(playerid);
    }
    if(IsPlayerConnected(playerid)) RussianDialog(playerid,-1,DIALOG_STYLE_MSGBOX,"","","","");
    if(clone!=INVALID_VEHICLE_ID && IsValidVehicle(clone)) DestroyVehicle(clone);
    if(before!=INVALID_VEHICLE_ID && IsValidVehicle(before)) DestroyVehicle(before);
    return 1;
}
stock ShowWorkshop(playerid) {
    new v=WVehicle[playerid];
    if(!v) return 0;
    new body[1000];
    format(body,sizeof body,"Цвета %d и %d\nОкраска %d (3 — без окраски)\nСовместимые детали GTA\nМотор %d, тормоза %d, сцепление %d\nБак %d, навигатор %d, броня %d\nПодтвердить сборку за $%d\nОтменить и выйти\nУзлы, склад и сохранённые сборки",WValues[playerid][0],WValues[playerid][1],WValues[playerid][2],WValues[playerid][3],WValues[playerid][4],WValues[playerid][5],WValues[playerid][6],WValues[playerid][7],WValues[playerid][8],TuneCost(v,WValues[playerid],WParts[playerid]));
    new title[320];format(title,sizeof title,"Мастерская · №%d",VehicleID[v]);
    return RussianDialog(playerid,TUNE_MENU,DIALOG_STYLE_LIST,title,body,"Выбрать","Отмена");
}
stock bool:BeginWorkshop(playerid,v) {
    if(WVehicle[playerid] || !CarStopped(v) || VehicleInWorkshop(v) || !SupportedTuneModel(VModel[v]) || !FieldCanManage(playerid,v) || !CanDriveCar(playerid,v) || FieldIsTowing(v) || DownUntil[playerid] || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || !PoweredWorkshop(playerid) || NearestVehicle(playerid)!=v) return false;
    for(new p;p<MAX_PLAYERS;p++) if(IsPlayerConnected(p) && GetPlayerVehicleID(p)==v) return false;
    Capture(playerid);
    WPos[playerid][0]=PX[playerid];
    WPos[playerid][1]=PY[playerid];
    WPos[playerid][2]=PZ[playerid];
    WPos[playerid][3]=PA[playerid];
    new Float:x,Float:y,Float:z,Float:a;
    GetVehiclePos(v,x,y,z);
    GetVehicleZAngle(v,a);
    new clone=CreateVehicle(VModel[v],x,y,z,a,VTune[v][0],VTune[v][1],-1);
    if(clone==INVALID_VEHICLE_ID) return false;
    WBase[playerid]=NearBase(playerid);
    WVehicle[playerid]=v;
    WStable[playerid]=VehicleID[v];
    WRevision[playerid]=VRevision[v];
    WUntil[playerid]=gettime()+120;
    WClone[playerid]=clone;
    new before=CreateVehicle(VModel[v],x-6.2,y,z,a,VTune[v][0],VTune[v][1],-1);
    WBefore[playerid]=before;
    if(before!=INVALID_VEHICLE_ID) {
        SetVehicleVirtualWorld(before,10000+playerid);
        ApplyTuneValues(before,VTune[v],VParts[v]);
        SetVehicleParamsEx(before,0,1,0,1,0,0,0);
    }
    ModResetDraft(playerid,v);
    for(new i;i<TUNE_FIELDS;i++) WValues[playerid][i]=VTune[v][i];
    for(new s;s<17;s++) WParts[playerid][s]=VParts[v][s];
    ApplyTuneValues(clone,WValues[playerid],WParts[playerid]);
    SetVehicleVirtualWorld(clone,10000+playerid);
    SetVehicleParamsEx(clone,0,1,0,1,0,0,0);
    SetPlayerVirtualWorld(playerid,10000+playerid);
    BuildWorkshopDecor(playerid,x,y,z);
    PutPlayerInVehicle(playerid,clone,0);
    TogglePlayerControllable(playerid,false);
    SetPlayerCameraPos(playerid,x+1,y+15,z+6);
    SetPlayerCameraLookAt(playerid,before!=INVALID_VEHICLE_ID?x-2.6:x,y,z);
    ShowWorkshop(playerid);
    return true;
}
stock ParseTuneInput(const input[],out[],max) {
    new at,count;
    while(input[at] && count<max) {
        while(input[at] && input[at]<=32) at++;
        if(!input[at]) break;
        new n,digits;
        while(input[at] && input[at]>32) {
            if(input[at]<'0' || input[at]>'9' || digits>=3) return -1;
            n=n*10+input[at++]-'0';
            digits++;
        }
        out[count++]=n;
    }
    while(input[at] && input[at]<=32) at++;
    return input[at] ? -1:count;
}
stock WorkshopResponse(playerid,dialogid,response,listitem,const input[]) {
    if(ModWorkshopResponse(playerid,dialogid,response,listitem)) return 1;
    if(dialogid<TUNE_MENU || dialogid>TUNE_CONFIRM) return 0;
    if(!WVehicle[playerid]) return 1;
    if(!response) {
        if(dialogid==TUNE_MENU) CancelWorkshop(playerid);
        else ShowWorkshop(playerid);
        return 1;
    }
    new v=WVehicle[playerid];
    if(WUntil[playerid]<=gettime() || VehicleID[v]!=WStable[playerid] || !FieldCanManage(playerid,v)) {
        CancelWorkshop(playerid);
        return 1;
    }
    if(dialogid==TUNE_MENU) {
        switch(listitem) {
            case 0:RussianDialog(playerid,TUNE_COLOURS,DIALOG_STYLE_INPUT,"Цвета","Введи два номера цвета GTA от 0 до 255. Например: 3 1","Примерить","Назад");
            case 1:RussianDialog(playerid,TUNE_PAINT,DIALOG_STYLE_INPUT,"Окраска","Введи 0, 1 или 2. Чтобы снять окраску, введи 3.","Примерить","Назад");
            case 2:{
                new body[6000],line[70];
                strcat(body,"Снять все детали\n");
                WCatalogCount[playerid]=0;
                for(new c=1000;c<=1193;c++) if(VehicleCanHaveComponent(VModel[v],c) && _:GetVehicleComponentType(c)>=0 && _:GetVehicleComponentType(c)<=16) {
                    WCatalog[playerid][WCatalogCount[playerid]++]=c;
                    format(line,sizeof line,"%s %d | $150\n",TunePartNames[_:GetVehicleComponentType(c)],c);
                    strcat(body,line);
                }
                RussianDialog(playerid,TUNE_PARTS,DIALOG_STYLE_LIST,"Совместимые детали GTA",body,"Примерить","Назад");
            }
            case 3,4:RussianDialog(playerid,TUNE_STATS,DIALOG_STYLE_INPUT,"Характеристики машины","Введи уровни: мотор, тормоза, сцепление, бак, навигатор, броня.\nУровни от 0 до 3. Навигатор: 0 или 1. Пример: 1 1 1 1 1 0.\nУсиленный двигатель и броня увеличивают расход топлива.","Примерить","Назад");
            case 5:{
                new body[670];
                ModCompare(playerid,v,body,sizeof body);
                RussianDialog(playerid,TUNE_CONFIRM,DIALOG_STYLE_MSGBOX,"Подтвердить покупку тюнинга",body,"Купить","Назад");
            }
            case 7:ModShowSlots(playerid);
            default:CancelWorkshop(playerid);
        }
        return 1;
    }
    if(dialogid==TUNE_CONFIRM) {
        new bool:ok=CommitTuning(playerid,v,WValues[playerid],WParts[playerid],WRevision[playerid]);
        if(ok) {CancelWorkshop(playerid);Message(playerid,true);}
        else {RussianChat(playerid,BAD,"Проверь питание, состояние машины, деньги и место для груза.");ShowWorkshop(playerid);}
        return 1;
    }
    new temp[6],old[TUNE_FIELDS];
    for(new i;i<TUNE_FIELDS;i++) old[i]=WValues[playerid][i];
    if(dialogid==TUNE_COLOURS && ParseTuneInput(input,temp,2)==2) {
        WValues[playerid][0]=temp[0];
        WValues[playerid][1]=temp[1];
    }
    if(dialogid==TUNE_PAINT && ParseTuneInput(input,temp,1)==1) WValues[playerid][2]=temp[0];
    if(dialogid==TUNE_STATS && ParseTuneInput(input,temp,6)==6) for(new i;i<6;i++) WValues[playerid][i+3]=temp[i];
    if(dialogid==TUNE_PARTS) {
        if(listitem==0) {
            for(new s;s<17;s++) WParts[playerid][s]=0;
        }
        else if(listitem>0 && listitem<=WCatalogCount[playerid]) {
            new part=WCatalog[playerid][listitem-1];
            WParts[playerid][_:GetVehicleComponentType(part)]=part;
        }
    }
    if(!ValidTuneDraft(v,WValues[playerid],WParts[playerid])) {
        for(new i;i<TUNE_FIELDS;i++) WValues[playerid][i]=old[i];
        RussianChat(playerid,BAD,"Эти детали или настройки несовместимы с машиной.");
    }
    ApplyTuneValues(WClone[playerid],WValues[playerid],WParts[playerid]);
    ShowWorkshop(playerid);
    return 1;
}
forward HandlingTick();
public HandlingTick() {
    if(!Healthy) return 1;
    for(new p;p<MAX_PLAYERS;p++) if(WVehicle[p] && WUntil[p]<=gettime()) CancelWorkshop(p);
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && !DownUntil[p] && !WVehicle[p] && GetPlayerState(p)==PLAYER_STATE_DRIVER) {
        new v=GetPlayerVehicleID(p);
        if(!VehicleID[v] || VDead[v] || !CanDriveCar(p,v)) continue;
        new Float:x,Float:y,Float:z;
        GetVehiclePos(v,x,y,z);
        new Float:distance=floatsqroot((x-VLastPos[v][0])*(x-VLastPos[v][0])+(y-VLastPos[v][1])*(y-VLastPos[v][1])+(z-VLastPos[v][2])*(z-VLastPos[v][2]));
        if(distance<100.0) {VOdometer[v]+=distance/1000.0;FieldDriveWear(v,x,y,distance); }
        VLastPos[v][0]=x;
        VLastPos[v][1]=y;
        VLastPos[v][2]=z;
        new Float:health;
        GetVehicleHealth(v,health);
        if(health<VLastHealth[v]) ModImpact(v,VLastHealth[v]-health);
        if((VArmour[v]>0 || ModArmorFactor(v)>0.0) && health>250 && health<VLastHealth[v] && VLastHealth[v]-health<300) {
            health+=(VLastHealth[v]-health)*(0.08*VArmour[v]+ModArmorFactor(v));
            SetVehicleHealth(v,health);
        }
        VLastHealth[v]=health;
        if(VTyres[v]<25.0) {
            GetVehicleVelocity(v,x,y,z);
            new Float:flatSpeed=floatsqroot(x*x+y*y);
            if(flatSpeed>0.34 && floatabs(z)<0.10) SetVehicleVelocity(v,x*0.34/flatSpeed,y*0.34/flatSpeed,z);
        }
        if(!HandlingAssist) continue;
        new KEY:keys,updown,leftright;
        GetPlayerKeys(p,keys,updown,leftright);
        GetVehicleVelocity(v,x,y,z);
        new Float:speed=floatsqroot(x*x+y*y);
        if(speed<0.03 || speed>1.5 || floatabs(z)>0.08) continue;
        new Float:factor=1.0,Float:heading;GetVehicleZAngle(v,heading);
        new engine,lights,alarm,doors,bonnet,boot,objective;GetVehicleParamsEx(v,engine,lights,alarm,doors,bonnet,boot,objective);
        new Float:along=x*(-floatsin(heading,degrees))+y*floatcos(heading,degrees);
        if(engine==1 && VFuel[v]>0.0 && VBattery[v]>0.0 && VEngine[v]>0.0 && along>0.02 && (keys & KEY_SPRINT) && !(keys & (KEY_JUMP | KEY_HANDBRAKE)) && VTune[v][3]>0 && speed<0.65+0.08*VTune[v][3]-0.025*VArmour[v]) factor+=0.008*VTune[v][3];
        if(keys & (KEY_JUMP | KEY_HANDBRAKE)) factor-=0.02*VTune[v][4];
        if(engine==1 && along>0.02 && speed<0.55 && ModPull(v)>1.02 && !(keys & KEY_HANDBRAKE)) factor+=0.018*(ModPull(v)-1.0);
        x*=factor;
        y*=factor;
        new Float:spring=ModSpringFactor(v);
        if((VTune[v][5]>0 || spring>1.01) && VTyres[v]>25.0) {
            new Float:a;
            GetVehicleZAngle(v,a);
            new Float:fx=-floatsin(a,degrees),Float:fy=floatcos(a,degrees),Float:forwardSpeed=x*fx+y*fy,Float:grip=0.015*VTune[v][5]+0.021*(spring-1.0);
            x=x*(1-grip)+fx*forwardSpeed*grip;
            y=y*(1-grip)+fy*forwardSpeed*grip;
        }
        if(factor!=1.0 || VTune[v][5] || spring>1.01) SetVehicleVelocity(v,x,y,z);
    }
    return 1;
}
public OnVehicleMod(playerid,vehicleid,componentid) {
#pragma unused playerid,componentid
    ApplySavedTuning(vehicleid);
    return 0;
}
public OnVehiclePaintjob(playerid,vehicleid,paintjobid) {
#pragma unused playerid,paintjobid
    ApplySavedTuning(vehicleid);
    return 0;
}
public OnVehicleRespray(playerid,vehicleid,color1,color2) {
#pragma unused playerid,color1,color2
    ApplySavedTuning(vehicleid);
    return 0;
}
stock CaptureWorkshopPosition(playerid) {
    if(!WVehicle[playerid]) return 0;
    PX[playerid]=WPos[playerid][0];
    PY[playerid]=WPos[playerid][1];
    PZ[playerid]=WPos[playerid][2];
    PA[playerid]=WPos[playerid][3];
    return 1;
}
stock StageVehicleOdometer(v) {
    new q[220];
    format(q,sizeof q,"UPDATE vehicle_tuning SET odometer=%.6f WHERE vehicle_id=%d;",VOdometer[v],VehicleID[v]);
    return SQL(q);
}
stock Float:TuneFuelRate(v) {
    return ModFuel(v)*ModPayloadFuel(v,VehicleCapacity(v))*FieldFuelFactor(v)*(1.0+0.15*VTune[v][3]+0.1*VArmour[v])/(1.0+0.25*VTune[v][6]);
}

stock Float:RefuelAmount(v) {return ModTankFill(v)*25.0/(1.0+0.25*VTune[v][6]);}
