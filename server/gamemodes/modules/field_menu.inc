// The native Russian list is the production interface for this release.
#define FIELD_INTRO_PAGE 44
#define FIELD_BOARD_PAGE 45
#define FIELD_JOB_PAGE 46

new FieldSelectedJob[MAX_PLAYERS],FieldSelectedCycle[MAX_PLAYERS];

stock FieldIntroCards(p) {
    new stage,site;
    if(!FieldIntroRead(p,stage,site)) return 0;
    TerminalHeader(p,"Первая вылазка");
    if(stage==3) {
        TerminalCard(p,0,"Отметить транспорт","Проверь дверь, топливо и состояние двигателя","road:near");
        TerminalCard(p,1,"Доска отряда","Общие вылазки с наградой для поселения","page:45");
        return 1;
    }
    if(stage==2) {
        TerminalCard(p,0,"Отметить ворота","Вернись в ближайший лагерь","fi:return");
        TerminalCard(p,1,"Забрать набор","В лагере: отмычка и бинт · нужно 2 места","fi:finish");
        return 1;
    }
    if(stage==1) {
        TerminalCard(p,0,"Продолжить маршрут","У ящика нажми Alt → Обыскать","fi:route");
        TerminalCard(p,1,"Найти машину по пути","У машины нажми Alt и проверь состояние","road:near");
        return 1;
    }
    new Float:x,Float:y,Float:z,bool:used[sizeof WorldLocation];
    GetPlayerPos(p,x,y,z);
    for(new i;i<3;i++) {
        new target=RoadCacheNearest(x,y,used,1500.0);
        if(target<0) break;
        used[target]=true;
        new title[140],detail[140],action[40];
        new Float:dx=x-RoadCachePos[target][0],Float:dy=y-RoadCachePos[target][1];
        format(title,sizeof title,"%s",RoadCacheNames[floatround(WorldLocation[target][3])]);
        format(detail,sizeof detail,"%.0f м · обыскать ящик и вернуться в лагерь",floatsqroot(dx*dx+dy*dy));
        format(action,sizeof action,"fi:start:%d",target);
        TerminalCard(p,i,title,detail,action);
    }
    TerminalCard(p,4,"Подготовка","Ворота: Alt → Вызвать охрану. В пути иди тихо.","/help");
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
    if(!strfind(action,"fi:start:")) {
        new site=strval(action[9]);
        if(FieldIntroStart(p,site)) {
            TerminalClose(p);
            SetPlayerCheckpoint(p,RoadCachePos[site][0],RoadCachePos[site][1],RoadCachePos[site][2],5.0);
            HudNotice(p,"Точка отмечена. Обыщи ящик через Alt и вернись в лагерь.");
        } else {TerminalClose(p);HudNotice(p,"Начни вылазку из любого основного лагеря.");}
        return true;
    }
    if(!strcmp(action,"fi:route") || !strcmp(action,"fi:return") || !strcmp(action,"fi:finish")) {
        new stage,site;
        FieldIntroRead(p,stage,site);
        TerminalClose(p);
        if(!strcmp(action,"fi:return") && stage==2) MarkCampEntrance(p,TabletNearestCamp(p));
        else if(!strcmp(action,"fi:route") && stage==1 && site>=0 && site<sizeof WorldLocation && RoadCacheActive[site]) {
            SetPlayerCheckpoint(p,RoadCachePos[site][0],RoadCachePos[site][1],RoadCachePos[site][2],5.0);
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
                    SetPlayerCheckpoint(p,RoadCachePos[next][0],RoadCachePos[next][1],RoadCachePos[next][2],5.0);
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
