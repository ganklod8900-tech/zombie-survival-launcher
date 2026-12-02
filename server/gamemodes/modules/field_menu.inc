// The native Russian list is the production interface for this release.
#define FIELD_INTRO_PAGE 44
#define FIELD_BOARD_PAGE 45
#define FIELD_JOB_PAGE 46

new FieldSelectedJob[MAX_PLAYERS],FieldSelectedCycle[MAX_PLAYERS];

stock IntroStreetDone(p) {
    if(PlayerCamp(p)>=0) return 0;
    new nearest=-1,Float:best=100000000.0,Float:x,Float:y,Float:z;
    GetPlayerPos(p,x,y,z);
    for(new c;c<CAMP_COUNT;c++) if(CampIntegrity[c]>0) {
        new Float:dx=x-CampGateX[c],Float:dy=y-CampGateY[c],Float:distance=dx*dx+dy*dy;
        if(distance<best) {best=distance;nearest=c;}
    }
    return MarkCampEntrance(p,nearest,false);
}
stock IntroSpawnHint(p) {
    if(IsPlayerNPC(p) || DownUntil[p] || GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0) return 0;
    new stage,site;
    if(!FieldIntroRead(p,stage,site) || stage>=3) return 0;
    if(stage==2) {
        if(IntroStreetDone(p)) HudNotice(p,"Цель: вернись в лагерь. У отмеченных ворот вызови охрану через Alt.",12);
        else if(PlayerCamp(p)>=0) HudNotice(p,"Забери награду: M → Что делать сейчас → Забрать набор.",12);
        else HudNotice(p,"Цель: вернись в лагерь. Маршруты доступны на тактической карте.",12);
    } else if(PlayerCamp(p)>=0) {
        MarkCampEntrance(p,PlayerCamp(p),false);
        HudNotice(p,"Первая цель: выйди через отмеченные ворота и обыщи улицу. Подробнее в меню M.",12);
    } else HudNotice(p,"Первая цель: Alt → Обыскать улицу. Подробности в меню M.",12);
    return 1;
}
stock IntroCrossingHint(p,c) {
    if(IsPlayerNPC(p) || DownUntil[p]) return 0;
    new stage,site;
    if(!FieldIntroRead(p,stage,site)) return 0;
    if(c>=0 && stage==2) return HudNotice(p,"Ты в лагере. Открой M → Что делать сейчас → Забрать набор.",10);
    if(c<0 && stage<2) return HudNotice(p,"Остановись за воротами: Alt → Обыскать улицу.",10);
    return 0;
}
stock FieldIntroCards(p) {
    new stage,site;
    if(!FieldIntroRead(p,stage,site)) return 0;
    TerminalHeader(p,"Что делать сейчас");
    if(stage>=3) {
        new detail[150];TabletObjective(p,detail,sizeof detail);
        TerminalCard(p,0,"Продолжить кампанию",detail,"track:objective");
        TerminalCard(p,1,"Отметить транспорт","У машины нажми Alt: замок, топливо, багажник","road:near");
        TerminalCard(p,2,"Доска отряда","Совместные вылазки за наградами","page:45");
        return 1;
    }
    if(stage==2) {
        if(PlayerCamp(p)>=0) TerminalCard(p,0,"3. Забрать набор","Отмычка и бинт · освободи 2 места в рюкзаке","fi:finish");
        else TerminalCard(p,0,"3. Вернуться в лагерь","Отметь ворота и вызови охрану через Alt","fi:return");
        return 1;
    }
    if(PlayerCamp(p)>=0) TerminalCard(p,0,"1. Выйти из лагеря","Отметь ворота. У них нажми Alt → Вызвать охрану","fi:exit");
    TerminalCard(p,1,"2. Обыскать улицу","За стенами остановись и нажми Alt → Обыскать улицу. Стой на месте 4 секунды.","street:search");
    if(stage==1 && site>=0 && site<sizeof WorldLocation && RoadCacheActive[site])
        TerminalCard(p,3,"Продолжить поиск отмеченного ящика","Подойди к ящику и нажми Alt → Обыскать ящик","fi:route");
    else if(PlayerCamp(p)>=0) {
        new Float:x,Float:y,Float:z,bool:used[sizeof WorldLocation];
        GetPlayerPos(p,x,y,z);
        new target=RoadCacheNearest(x,y,used,1500.0);
        if(target>=0) {
            new action[40];format(action,sizeof action,"fi:start:%d",target);
            TerminalCard(p,3,"Альтернативный путь: ящик припасов","Отметить отдельный тайник за лагерем",action);
        }
    }
    return 1;
}
stock FieldBoardCards(p) {
    TerminalHeader(p,"Доска отряда · прогресс общий");
    TerminalCard(p,FIELD_JOBS,"Ночной конвой","Склад в доках · доставить ящик в Энджел-Пайн","page:47");
    for(new job;job<FIELD_JOBS;job++) {
        new cycle,camp,site,progress,needed,due,cooldown,desc[160],action[32];
        if(!FieldJobRead(job,cycle,camp,site,progress,needed,due,cooldown)) continue;
        if(cooldown) format(desc,sizeof desc,"%s · новое задание после паузы",CampNames[camp]);
        else format(desc,sizeof desc,"%s · %d/%d · %d мин",CampNames[camp],progress,needed,(due>gettime()?(due-gettime()+59)/60:0));
        format(action,sizeof action,"fj:view:%d",job);
        TerminalCard(p,job,FieldJobNames[job],desc,action);
    }
    return 1;
}
stock FieldJobCards(p) {
    new job=FieldSelectedJob[p],cycle,camp,site,progress,needed,due,cooldown;
    if(!FieldJobRead(job,cycle,camp,site,progress,needed,due,cooldown)) return FieldBoardCards(p);
    FieldSelectedCycle[p]=cycle;
    TerminalHeader(p,FieldJobNames[job]);
    TerminalCard(p,0,"К доске заданий","Задания доступны всему отряду","page:45");
    if(cooldown || due<=gettime()) {
        TerminalCard(p,1,"Задание закрыто","Дождись следующего цикла","page:45");
        return 1;
    }
    if(job==3 || progress>=needed) {
        TerminalCard(p,1,"Отметить лагерь",CampNames[camp],"fj:route");
        TerminalCard(p,2,job==3?"Починить и сдать":"Сдать в лагере",job==3?"2 детали и 1 топливо · у южных ворот":"Награда пополнит общий склад, тебе — опыт","fj:finish");
    } else {
        new const instructions[][]={
            "Упаковать медицинский груз","Извлечь батарейный модуль","Забрать груз до истечения срока",
            "Восстановить питание","Осмотреть и расчистить подход","Позвать выжившего или поднять напарника вне лагеря"
        };
        TerminalCard(p,1,"Отметить место","Маршрут к следующему шагу","fj:route");
        TerminalCard(p,2,"Выполнить на месте",instructions[job],"fj:visit");
    }
    return 1;
}
stock bool:FieldMenuAction(p,const action[]) {
    if(!strcmp(action,"fi:exit")) {
        TerminalClose(p);
        new c=PlayerCamp(p);
        if(c>=0 && MarkCampEntrance(p,c,false)) HudNotice(p,"У отмеченных ворот нажми Alt → Вызвать охрану.");
        return true;
    }
    if(!strfind(action,"fi:start:")) {
        new site=strval(action[9]);
        if(FieldIntroStart(p,site)) {
            TerminalClose(p);
            FieldWaypoint(p,RoadCachePos[site][0],RoadCachePos[site][1],RoadCachePos[site][2],5.0);
            HudNotice(p,"Точка отмечена. Обыщи ящик через Alt и вернись в лагерь.");
        } else {TerminalClose(p);HudNotice(p,"Начни вылазку из любого основного лагеря.");}
        return true;
    }
    if(!strcmp(action,"fi:route") || !strcmp(action,"fi:return") || !strcmp(action,"fi:finish")) {
        new stage,site;
        FieldIntroRead(p,stage,site);
        TerminalClose(p);
        if(!strcmp(action,"fi:return") && stage==2) {
            if(IntroStreetDone(p)) HudNotice(p,"Ворота отмечены. У них нажми Alt → Вызвать охрану.");
            else HudNotice(p,"Исправных ворот поблизости нет. Найди лагерь на тактической карте.");
        }
        else if(!strcmp(action,"fi:route") && stage==1 && site>=0 && site<sizeof WorldLocation && RoadCacheActive[site]) {
            FieldWaypoint(p,RoadCachePos[site][0],RoadCachePos[site][1],RoadCachePos[site][2],5.0);
            HudNotice(p,"Цель: обыскать отмеченный ящик.");
        } else if(!strcmp(action,"fi:finish")) {
            if(FieldIntroFinish(p)) HudNotice(p,"Вылазка завершена. Ты получил отмычку и бинт.");
            else HudNotice(p,"Вернись в лагерь. Для набора нужны 2 свободных места и меньше 5 отмычек.");
        }
        return true;
    }
    if(!strfind(action,"fj:view:")) {
        FieldSelectedJob[p]=strval(action[8]);
        TerminalShow(p,FIELD_JOB_PAGE);
        return true;
    }
    if(!strcmp(action,"fj:route") || !strcmp(action,"fj:visit") || !strcmp(action,"fj:finish")) {
        new job=FieldSelectedJob[p],cycle,camp,site,progress,needed,due,cooldown;
        new ok=FieldJobRead(job,cycle,camp,site,progress,needed,due,cooldown) && cycle==FieldSelectedCycle[p] && !cooldown && due>gettime();
        TerminalClose(p);
        if(!ok) {HudNotice(p,"Задание изменилось. Открой доску заново.");return true;}
        if(!strcmp(action,"fj:route")) {
            if(job==3 || progress>=needed) MarkCampEntrance(p,camp);
            else {
                new next=FieldJobWaypoint(job,cycle,camp,site,progress);
                if(next>=0) {
                    FieldWaypoint(p,RoadCachePos[next][0],RoadCachePos[next][1],RoadCachePos[next][2],5.0);
                    HudNotice(p,"Место задания отмечено.");
                }
            }
        } else if(!strcmp(action,"fj:visit")) {
            if(FieldJobVisit(p,job,cycle)) HudNotice(p,"Шаг выполнен для всего отряда.");
        } else {
            HudNotice(p,FieldJobFinish(p,job,cycle)?"Задание сдано. Награда в общем запасе лагеря.":"Проверь лагерь, прогресс и требуемые материалы.");
        }
        return true;
    }
    return false;
}
