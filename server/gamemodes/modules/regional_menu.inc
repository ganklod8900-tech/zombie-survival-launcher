new const FieldSignalNames[][]={"Сюда","Опасность","Вижу транспорт","Нужна помощь"};
new const FieldLayerNames[][]={"Укрытия","Транспорт и топливо","Опасность","Задания","Данные разведки"};

stock FieldRouteRisk(route) {
    new region=FieldRouteRegions[route],incident=FieldIncidentSite(region);
    for(new step;step<sizeof FieldRouteSites[];step++) {
        new site=FieldRouteSites[route][step];
        if(site<0) break;
        if(incident==site && FieldIncidentKind(region)==1) return 1;
        for(new h;h<sizeof LWHordeState;h++) if(LWHordeState[h]<3) {
            new Float:dx=LWHordePos[h][0]-WorldLocation[site][0],Float:dy=LWHordePos[h][1]-WorldLocation[site][1];
            if(dx*dx+dy*dy<180.0*180.0) return 1;
        }
    }
    return 0;
}
stock RegionalCards(p,page) {
    new action[64],name[160],detail[185],row;
    switch(page) {
        case REGION_PAGE: {
            TerminalHeader(p,"Штат после карантина");
            for(new r;r<FIELD_REGIONS;r++) {
                format(action,sizeof action,"region:pick:%d",r);
                TerminalCard(p,r,RegionNames[r],RegionGuide[r],action);
            }
            TerminalCard(p,5,"Слои карты","Укрытия, транспорт, опасность, задания и разведка","page:50");
            TerminalCard(p,8,"Штат после отключения","Новые локации и электросеть","page:72");
            TerminalCard(p,6,"Метки отряда","Поставить метку или найти напарника","page:51");
            if(FieldWaypointActive[p]) TerminalCard(p,7,"Снять отметку",FieldWaypointName[p],"region:clear");
        }
        case ROUTES_PAGE: {
            new r=FieldRegionSelected[p];
            TerminalHeader(p,RegionNames[r]);
            for(new i;i<sizeof FieldRouteNames;i++) if(FieldRouteRegions[i]==r) {
                format(action,sizeof action,"region:route:%d",i);
                format(detail,sizeof detail,"%s · %s",FieldRouteFoot[i]?"Пеший маршрут":"Маршрут на машине",FieldRouteRisk(i)?"орда замечена у точки":"известных угроз нет");
                TerminalCard(p,row++,FieldRouteNames[i],detail,action);
            }
            new site=FieldIncidentSite(r),type=FieldIncidentKind(r);
            if(site>=0) {
                if(!RegionSiteName(site,name,sizeof name)) format(name,sizeof name,"У точки №%02d",site+1);
                format(detail,sizeof detail,"%s · ещё %d мин",name,(1800-gettime()%1800+59)/60);
                format(action,sizeof action,"road:cache:%d",site);
                TerminalCard(p,row++,type==0?"Запас эвакуации":type==1?"Скопление заражённых":"Брошенная канистра",detail,action);
            }
            TerminalCard(p,row++,"Разведданные","Время наблюдения и последние машины","page:50");
            if(r==REGION_SF) TerminalCard(p,row++,"Ночной конвой","Склад в доках и доставка в Энджел-Пайн","page:47");
            TerminalCard(p,row,"Все регионы","Выбрать другой район","page:48");
        }
        case INTEL_PAGE: {
            TerminalHeader(p,FieldLayerNames[FieldLayer[p]]);
            for(new i;i<sizeof FieldLayerNames;i++) if(i!=FieldLayer[p]) {
                format(action,sizeof action,"region:layer:%d",i);
                TerminalCard(p,row++,FieldLayerNames[i],"Переключить слой",action);
            }
            switch(FieldLayer[p]) {
                case 0: for(new c;c<CAMP_COUNT;c++) {
                    format(action,sizeof action,"camp:%d",c);
                    format(detail,sizeof detail,"Шлюз %d%% · %s",CampIntegrity[c],CampLit[c]?"свет включён":"свет отключён");
                    TerminalCard(p,row++,CampNames[c],detail,action);
                }
                case 1: {
                    TerminalCard(p,row++,"Брошенный транспорт","Отметить ближайшую машину","road:near");
                    TerminalCard(p,row++,"Мои машины","Отметить свою машину по ключу","page:4");
                    TerminalCard(p,row++,"Промышленная заправка","Тайник в пустыне","road:cache:60");
                    TerminalCard(p,row++,"Ночной конвой","Отметить машину с грузом","page:47");
                }
                case 2: {
                    TerminalCard(p,row++,"Орды","Последние позиции и направление","lwpage:38");
                    TerminalCard(p,row++,"Событие мира","Текущая опасность или запас припасов","lwpage:23");
                }
                case 3: {
                    TerminalCard(p,row++,"Первая вылазка","Короткий маршрут к тайнику и обратно","page:44");
                    TerminalCard(p,row++,"Доска отряда","Задания, оборона и конвой","page:45");
                    TerminalCard(p,row++,"Кампания","Текущая общая цель","track:objective");
                }
                case 4: {
                    new q[280];format(q,sizeof q,"SELECT site,seen,car,car_seen FROM field_observations WHERE account=%d ORDER BY seen DESC LIMIT 7;",Account[p]);
                    new DBResult:r=DB_ExecuteQuery(Database,q);
                    if(r) {
                        for(new i,n=DB_GetRowCount(r);i<n;i++) {
                            new s=DB_GetFieldInt(r,0),age=(gettime()-DB_GetFieldInt(r,1))/60;
                            if(s>=0 && s<sizeof WorldLocation && RoadCacheActive[s]) {
                                if(!RegionSiteName(s,name,sizeof name)) format(name,sizeof name,"%s %02d",RoadCacheNames[floatround(WorldLocation[s][3])],s+1);
                                if(DB_GetFieldInt(r,2)) format(detail,sizeof detail,"Осмотрено %d мин назад · машину видели %d мин назад",age<0?0:age,(gettime()-DB_GetFieldInt(r,3))/60);
                                else format(detail,sizeof detail,"Осмотрено %d мин назад · машина не отмечена",age<0?0:age);
                                format(action,sizeof action,"road:cache:%d",s);
                                TerminalCard(p,row++,name,detail,action);
                            }
                            DB_SelectNextRow(r);
                        }
                        DB_FreeResultSet(r);
                    }
                    if(row==4) TerminalCard(p,row++,"Точки для разведки","Осмотри ближайшие тайники","page:43");
                }
            }
            TerminalCard(p,row,"Все регионы","Вернуться к маршрутам","page:48");
        }
        case SIGNALS_PAGE: {
            TerminalHeader(p,"Метки отряда");
            for(new i;i<sizeof FieldSignalNames;i++) {
                format(action,sizeof action,"region:ping:%d",i);
                TerminalCard(p,row++,FieldSignalNames[i],"Поставить там, где ты стоишь · 12 минут",action);
            }
            new q[390];format(q,sizeof q,"SELECT s.account,s.kind,s.placed,a.name FROM field_signals s JOIN accounts a ON a.id=s.account WHERE s.placed>%d ORDER BY s.placed DESC LIMIT 6;",gettime()-720);
            new DBResult:r=DB_ExecuteQuery(Database,q);
            if(r) {
                for(new i,n=DB_GetRowCount(r);i<n;i++) {
                    new kind=DB_GetFieldInt(r,1),placed=DB_GetFieldInt(r,2);
                    DB_GetFieldString(r,3,name,sizeof name);
                    format(detail,sizeof detail,"%s · %d мин назад",name,(gettime()-placed)/60);
                    format(action,sizeof action,"region:signal:%d:%d:%d",DB_GetFieldInt(r,0),kind,placed);
                    TerminalCard(p,row++,FieldSignalNames[kind],detail,action);
                    DB_SelectNextRow(r);
                }
                DB_FreeResultSet(r);
            }
            TerminalCard(p,row,"Команда","Вернуться к действиям отряда","page:6");
        }
        case QUICK_PAGE: {
            TerminalHeader(p,"Быстрые действия");
            format(detail,sizeof detail,"Alt+1 · %d в рюкзаке · останавливает кровотечение",ItemQty(p,10));
            TerminalCard(p,0,"Применить бинт",detail,"region:bandage");
            format(detail,sizeof detail,"Alt+2 · %d в рюкзаке · утоляет жажду",ItemQty(p,1));
            TerminalCard(p,1,"Выпить воду",detail,"region:water");
            TerminalCard(p,2,FieldLight[p]?"Убрать фонарь":"Достать фонарь","Alt+3 · ручной фонарь","region:light");
            TerminalCard(p,3,"Метки отряда","Предупредить друзей или попросить помощь","page:51");
        }
        case REGION_HELP_PAGE: {
            TerminalHeader(p,"Разведка и управление");
            TerminalCard(p,0,"Маршруты штата","Выбрать район и способ передвижения","page:48");
            TerminalCard(p,1,"Метки отряда","Обменяться местоположением","page:51");
            TerminalCard(p,2,"Быстрые действия","Бинт, вода и фонарь","page:52");
        }
    }
    return 1;
}

stock bool:RegionalAction(p,const action[]) {
    if(strfind(action,"region:")!=0) return false;
    if(!strfind(action,"region:pick:")) {
        new r=strval(action[12]);
        if(r>=0 && r<FIELD_REGIONS) {FieldRegionSelected[p]=r;TerminalShow(p,ROUTES_PAGE);}
    } else if(!strfind(action,"region:layer:")) {
        new layer=strval(action[13]);
        if(layer>=0 && layer<sizeof FieldLayerNames) {FieldLayer[p]=layer;TerminalShow(p,INTEL_PAGE);}
    } else if(!strfind(action,"region:route:")) {
        new route=strval(action[13]);
        TerminalClose(p);if(World[p]==0 && Inside[p]==0 && FieldRoutePoint(p,route,0)) HudNotice(p,"Первый участок отмечен. Следуй по точкам.");
    } else if(!strfind(action,"region:ping:")) {
        if(FieldSaveSignal(p,strval(action[12]))) TerminalShow(p,SIGNALS_PAGE);
        else {TerminalClose(p);HudNotice(p,"Метки можно ставить на улице с паузой в 8 секунд.");}
    } else if(!strfind(action,"region:signal:")) {
        new separator=strfind(action,":",false,14);
        new next=separator<0?-1:strfind(action,":",false,separator+1);
        TerminalClose(p);
        if(next>=0 && World[p]==0 && Inside[p]==0 &&
            FieldSelectSignal(p,strval(action[14]),strval(action[separator+1]),strval(action[next+1]))) HudNotice(p,"Метка отряда отмечена на радаре.");
        else HudNotice(p,"Метка устарела или находится за пределами здания.");
    } else if(!strcmp(action,"region:clear")) {
        FieldWaypointClear(p);TerminalShow(p,REGION_PAGE);
    } else {
        TerminalClose(p);
        new bool:ok;
        if(!strcmp(action,"region:bandage")) ok=FieldQuickUse(p,1);
        else if(!strcmp(action,"region:water")) ok=FieldQuickUse(p,2);
        else if(!strcmp(action,"region:light")) ok=FieldQuickUse(p,3);
        HudNotice(p,ok?"Готово.":"Проверь здоровье, жажду и запасы.");
    }
    return true;
}
