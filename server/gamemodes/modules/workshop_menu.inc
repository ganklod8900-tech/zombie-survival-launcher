#define MOD_NODES 230
#define MOD_SELECT 231
#define MOD_PROFILES 232
#define MOD_FABRICATE 233
#define MOD_RESTORE 234
#define MOD_DIAG 235
#define MOD_FAB_CONFIRM 236
#define MOD_DEPOT_PAGE 67
#define MOD_GIVE_PAGE 68
#define MOD_PEER_PAGE 69
#define MOD_TRACK_PAGE 70
#define MOD_STATUS_PAGE 71
new WModSlot[MAX_PLAYERS],WModRows[MAX_PLAYERS][MOD_STOCK+2],WModCount[MAX_PLAYERS];
new WModChosen[MAX_PLAYERS],WModGiving[MAX_PLAYERS];

stock ModCompare(p,v,text[],size) {
    new current[E_MOD_METRIC],draft[E_MOD_METRIC];
    ModCurrent(v,current);
    if(!ModDraft(p,v,draft)) return format(text,size,"Часть деталей стала недоступна. Проверь склад.");
    new mCargo=VehicleCapacity(v),dCargo=mCargo-current[M_CARGO]+draft[M_CARGO];
    new beforeNoise=FieldNoiseRadius(v),afterNoise=ModBaseNoise(v);
    if(draft[M_NOISE]<afterNoise) afterNoise=draft[M_NOISE];
    new Float:r=FieldFuelFactor(v)*(1.0+0.15*WValues[p][3]+0.1*WValues[p][8])/(1.0+0.25*WValues[p][6]);
    new range=floatround(VFuel[v]*0.2625/(r*float(draft[M_FUEL])/100.0*ModPayloadFuel(v,dCargo)));
    return format(text,size,"Слева текущая машина, справа черновик.\nВес узлов %d → %d кг · багажник %d → %d\nЗапас хода %d → %d км · шум %d → %d м\nТяга %d → %d%% · нагрузка подвески %d → %d%%\n%s\nВнешние детали и настройки $%d",
        current[M_MASS],draft[M_MASS],mCargo,dCargo,FieldRangeKm(v,VFieldBuild[v]),range,beforeNoise,afterNoise,
        current[M_PULL],draft[M_PULL],current[M_SPRING],draft[M_SPRING],
        ModProjectFits(p,v)?"Груз помещается":"Груз не помещается. Выгрузи часть перед установкой.",
        TuneCost(v,WValues[p],WParts[p]));
}
stock ModShowSlots(p) {
    new v=WVehicle[p];
    if(!v) return 0;
    new body[3300],line[240];
    for(new i;i<MOD_SLOTS;i++) {
        new id=WModDraft[p][i],kind,wear;
        if(id && ModRead(p,v,id,i,kind,wear)) format(line,sizeof line,"%s · %s · %d%%\n",ModSlotNames[i],PartCatalogue[kind][PartName],(wear+5)/10);
        else format(line,sizeof line,"%s · штатный узел\n",ModSlotNames[i]);
        strcat(body,line,sizeof body);
    }
    strcat(body,"Сохранённые сборки\nИзготовить узел на склад\nВосстановить узел на складе\nСравнить сборки\nВернуться к окраске и обвесу",sizeof body);
    return RussianDialog(p,MOD_NODES,DIALOG_STYLE_LIST,"Узлы машины",body,"Открыть","Назад");
}
stock ModPartList(p,dialogid) {
    new v=WVehicle[p],q[290],body[3800],line[180],n;
    if(dialogid==MOD_SELECT) {
        strcat(body,"Оставить штатный узел\n",sizeof body);
        WModRows[p][n++]=0;
        new slot=WModSlot[p];
        if(VModID[v][slot]) {
            format(line,sizeof line,"Оставить установленный узел · %s\n",PartCatalogue[VModKind[v][slot]][PartName]);
            strcat(body,line,sizeof body);
            WModRows[p][n++]=VModID[v][slot];
        }
        format(q,sizeof q,"SELECT id,kind,condition FROM workshop_parts WHERE account=%d AND slot=%d ORDER BY kind,condition DESC,id LIMIT %d;",Account[p],WModSlot[p],MOD_STOCK);
    } else format(q,sizeof q,"SELECT id,kind,condition FROM workshop_parts WHERE account=%d AND condition<1000 ORDER BY kind,condition DESC,id LIMIT %d;",Account[p],MOD_STOCK);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(r) {
        for(new i,count=DB_GetRowCount(r);i<count;i++) {
            new kind=DB_GetFieldInt(r,1),wear=DB_GetFieldInt(r,2);
            if(dialogid!=MOD_SELECT || ModFits(v,kind)) {
                format(line,sizeof line,"№%d · %s · %d%%\n",DB_GetFieldInt(r,0),PartCatalogue[kind][PartName],(wear+5)/10);
                WModRows[p][n++]=DB_GetFieldInt(r,0);
                strcat(body,line,sizeof body);
            }
            DB_SelectNextRow(r);
        }
        DB_FreeResultSet(r);
    }
    WModCount[p]=n;
    if(!n) return RussianDialog(p,MOD_DIAG,DIALOG_STYLE_MSGBOX,"Склад","Нет деталей, требующих восстановления.","Назад","");
    return RussianDialog(p,dialogid,DIALOG_STYLE_LIST,dialogid==MOD_SELECT?ModSlotNames[WModSlot[p]]:"Восстановить на 30% · 1 деталь и 1 лом",body,"Выбрать","Назад");
}
stock ModFabricationList(p) {
    new v=WVehicle[p],body[4200],line[180],n;
    for(new k;k<sizeof PartCatalogue;k++) if(ModFits(v,k)) {
        format(line,sizeof line,"%s · детали %d, лом %d\n",PartCatalogue[k][PartName],PartCatalogue[k][PartCost],PartCatalogue[k][PartScrap]);
        strcat(body,line,sizeof body);
        WModRows[p][n++]=k;
    }
    WModCount[p]=n;
    return RussianDialog(p,MOD_FABRICATE,DIALOG_STYLE_LIST,"Изготовить совместимый узел",body,"Выбрать","Назад");
}
stock ModWorkshopResponse(p,dialogid,response,item) {
    if(dialogid<MOD_NODES || dialogid>MOD_FAB_CONFIRM) return 0;
    if(!WVehicle[p]) return 1;
    new v=WVehicle[p];
    if(!FieldCanManage(p,v) || !CarStopped(v) || WUntil[p]<=gettime() ||
        VehicleID[v]!=WStable[p] || VRevision[v]!=WRevision[p]) {CancelWorkshop(p);return 1;}
    if(!response) {
        if(dialogid==MOD_NODES) ShowWorkshop(p);
        else ModShowSlots(p);
        return 1;
    }
    if(dialogid==MOD_NODES) {
        if(item>=0 && item<MOD_SLOTS) {WModSlot[p]=item;ModPartList(p,MOD_SELECT);}
        else if(item==MOD_SLOTS) RussianDialog(p,MOD_PROFILES,DIALOG_STYLE_LIST,"Сборки машины",
            "Запомнить как «Разведка»\nЗапомнить как «Конвой»\nЗагрузить «Разведка» в черновик\nЗагрузить «Конвой» в черновик","Выбрать","Назад");
        else if(item==MOD_SLOTS+1) ModFabricationList(p);
        else if(item==MOD_SLOTS+2) ModPartList(p,MOD_RESTORE);
        else if(item==MOD_SLOTS+3) {
            new report[660];ModCompare(p,v,report,sizeof report);
            RussianDialog(p,MOD_DIAG,DIALOG_STYLE_MSGBOX,"Сравнение",report,"К узлам","");
        } else ShowWorkshop(p);
        return 1;
    }
    if(dialogid==MOD_PROFILES) {
        if(item<0 || item>3 || !ModPreset(p,v,item%2,item<2))
            HudNotice(p,"Сборка недоступна. Проверь детали на складе.");
    } else if(dialogid==MOD_SELECT && item>=0 && item<WModCount[p]) {
        WModDraft[p][WModSlot[p]]=WModRows[p][item];
    } else if(dialogid==MOD_RESTORE && item>=0 && item<WModCount[p]) {
        HudNotice(p,ModRestore(p,WModRows[p][item])?"Состояние детали сохранено.":"Нужны инструменты, деталь и лом.");
    } else if(dialogid==MOD_FABRICATE && item>=0 && item<WModCount[p]) {
        new k=WModRows[p][item],info[310];WModChosen[p]=k;
        format(info,sizeof info,"%s\nВ личный склад · 100%%\nДетали %d, лом %d и инструменты.",PartCatalogue[k][PartName],PartCatalogue[k][PartCost],PartCatalogue[k][PartScrap]);
        return RussianDialog(p,MOD_FAB_CONFIRM,DIALOG_STYLE_MSGBOX,"Подтвердить изготовление",info,"Изготовить","Назад");
    } else if(dialogid==MOD_FAB_CONFIRM) {
        HudNotice(p,ModFabricate(p,WModChosen[p])?"Готово. Узел на складе.":"Мастерская должна работать. Проверь припасы и лимит склада.");
    }
    // The exterior remains on the two private clones while the draft changes.
    ModShowSlots(p);
    return 1;
}
stock ModDepotCards(p,page) {
    new action[76],line[180],title[150],row;
    if(page==MOD_STATUS_PAGE) {
        TerminalHeader(p,"Диагностика установленных узлов");
        new v=CarByID(FieldMenuStable[p]);
        if(v==INVALID_VEHICLE_ID || VDead[v] || (GetPlayerVehicleID(p)!=v && NearestVehicle(p)!=v)) {
            TerminalCard(p,0,"Подойди к машине","Осмотр доступен рядом с кузовом","page:55");
            return 1;
        }
        new const causes[][]={"без отметки","грунт и неровности","нагрузка и буксировка","столкновение","тяжёлая авария"};
        for(new slot;slot<MOD_SLOTS;slot++) if(VModID[v][slot]) {
            format(line,sizeof line,"%s · %d%% · %s",PartCatalogue[VModKind[v][slot]][PartName],(VModHealth[v][slot]+5)/10,causes[VModCause[v][slot]]);
            TerminalCard(p,row++,ModSlotNames[slot],line,"page:71");
        }
        if(!row) TerminalCard(p,0,"Штатные узлы","Установи комплект на рабочем верстаке","page:56");
        return 1;
    }
    if(page==MOD_TRACK_PAGE) {
        TerminalHeader(p,"Испытательный маршрут · Энджел-Пайн");
        TerminalCard(p,row++,"Ходовое испытание","Четыре отметки · авто без сцепки","mw:trial:0");
        TerminalCard(p,row++,"Буксировка","Тот же маршрут с одной машиной на сцепке","mw:trial:1");
        new v=GetPlayerVehicleID(p);
        if(!v) v=NearestVehicle(p);
        if(v>0 && v<MAX_VEHICLES && FieldCanManage(p,v)) {
            new q[280];
            format(q,sizeof q,"SELECT course,entry,seconds,fuel,load,pull FROM workshop_trials WHERE vehicle=%d ORDER BY course,entry;",VehicleID[v]);
            new DBResult:r=DB_ExecuteQuery(Database,q);
            if(r) {
                for(new i,n=DB_GetRowCount(r);i<n;i++) {
                    format(title,sizeof title,"%s · %s",ModCourseNames[DB_GetFieldInt(r,0)],DB_GetFieldInt(r,1)?"прошлый":"последний");
                    format(line,sizeof line,"%d сек · расход %.2f кан. · груз %d · тяга %d%%",DB_GetFieldInt(r,2),DB_GetFieldFloat(r,3),DB_GetFieldInt(r,4),DB_GetFieldInt(r,5));
                    TerminalCard(p,row++,title,line,"page:70");
                    DB_SelectNextRow(r);
                }
                DB_FreeResultSet(r);
            }
        }
        return 1;
    }
    if(page==MOD_DEPOT_PAGE) {
        TerminalHeader(p,"Склад узлов мастерской");
        format(line,sizeof line,"Мест занято %d/%d · установка и восстановление в мастерской",ModStockCount(p),MOD_STOCK);
        TerminalCard(p,0,"Просмотреть детали",line,"mw:stock");
        TerminalCard(p,1,"Испытательный маршрут","Зафиксировать время, груз и расход","page:70");
        TerminalCard(p,2,"Мастерская","Откроется у своей машины на рабочем верстаке","/tune");
        return 1;
    }
    if(page==MOD_PEER_PAGE) {
        TerminalHeader(p,"Кому передать деталь");
        for(new peer;peer<MAX_PLAYERS && row<11;peer++) if(peer!=p && TeamNear(p,peer,5.0) && !IsPlayerNPC(peer)) {
            GetPlayerName(peer,title,sizeof title);
            format(action,sizeof action,"mw:gift:%d:%d",peer,Generation[peer]);
            TerminalCard(p,row++,title,"Передать выбранный узел с текущим износом",action);
        }
        if(!row) TerminalCard(p,0,"Подойди к напарнику","Доступна передача в пяти метрах","page:68");
        return 1;
    }
    TerminalHeader(p,"Детали на складе · выбрать для передачи");
    new q[260];format(q,sizeof q,"SELECT id,kind,condition FROM workshop_parts WHERE account=%d ORDER BY id DESC LIMIT 10 OFFSET %d;",Account[p],WModSlot[p]*10);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(r) {
        for(new i,n=DB_GetRowCount(r);i<n;i++) {
            new id=DB_GetFieldInt(r,0),kind=DB_GetFieldInt(r,1);
            format(title,sizeof title,"№%d · %s",id,PartCatalogue[kind][PartName]);
            new family[100];ModFamilyLabel(kind,family,sizeof family);
            format(line,sizeof line,"%d%% · %s · %s",(DB_GetFieldInt(r,2)+5)/10,ModSlotNames[PartCatalogue[kind][PartSlot]],family);
            format(action,sizeof action,"mw:pick:%d",id);
            TerminalCard(p,row++,title,line,action);
            DB_SelectNextRow(r);
        }
        DB_FreeResultSet(r);
    }
    if(row==10 && WModSlot[p]<3) TerminalCard(p,row++,"Следующая страница","Остальные детали","mw:next");
    if(WModSlot[p]>0) TerminalCard(p,row++,"Предыдущая страница","Вернуться к недавним деталям","mw:prev");
    if(!row) TerminalCard(p,0,"Склад пуст","Найди узлы на карте или изготовь у мастера","page:67");
    return 1;
}
stock ModFamilyLabel(kind,label[],size) {
    new family=PartCatalogue[kind][PartFamily];
    if(family==MOD_ALL) return format(label,size,"все автомобили");
    if(family==MOD_TRUCK) return format(label,size,"грузовики");
    if(family==(MOD_CAR|MOD_UTILITY)) return format(label,size,"легковые и универсальные");
    return format(label,size,"универсальные и грузовые");
}
stock bool:ModDepotAction(p,const action[]) {
    if(strfind(action,"mw:")!=0) return false;
    if(!strfind(action,"mw:trial:")) {
        TerminalClose(p);
        if(!ModTrialSelect(p,strval(action[9]))) HudNotice(p,"Маршрут доступен снаружи, когда персонаж может вести машину.");
        return true;
    }
    if(!strcmp(action,"mw:stock")) {WModSlot[p]=0;TerminalShow(p,MOD_GIVE_PAGE);return true;}
    if(!strcmp(action,"mw:next")) {if(WModSlot[p]<3) WModSlot[p]++;TerminalShow(p,MOD_GIVE_PAGE);return true;}
    if(!strcmp(action,"mw:prev")) {if(WModSlot[p]) WModSlot[p]--;TerminalShow(p,MOD_GIVE_PAGE);return true;}
    if(!strfind(action,"mw:pick:")) {WModGiving[p]=strval(action[8]);TerminalShow(p,MOD_PEER_PAGE);return true;}
    if(!strfind(action,"mw:gift:")) {
        new end=strfind(action,":",false,8),peer=strval(action[8]);
        TerminalClose(p);
        new bool:ok=end>=0 && peer>=0 && peer<MAX_PLAYERS && Generation[peer]==strval(action[end+1]) && ModGive(p,peer,WModGiving[p]);
        HudNotice(p,ok?"Деталь передана на склад напарника.":"Требуются деталь на складе и напарник рядом.");
        return true;
    }
    if(!strcmp(action,"mw:salvage") && InteractionKind[p]==3 && InteractionValid(p)) {
        new v=InteractionID[p];TerminalClose(p);
        HudNotice(p,ModSalvage(p,v)?"Узел снят и отправлен на личный склад.":"Нужны инструменты и доступный донор.");
        return true;
    }
    if(!strcmp(action,"mw:lights")) {
        new v=GetPlayerVehicleID(p);TerminalClose(p);
        if(v>0 && v<MAX_VEHICLES && VehicleID[v] && ModToggleLights(p,v)) HudNotice(p,"Фары переключены.");
        else HudNotice(p,"Нужны рабочие экспедиционные фары.");
        return true;
    }
    return false;
}
