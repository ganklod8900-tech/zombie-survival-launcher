#define LW_INPUT_DIALOG 6310
stock LivingMenuCards(p,page) {
    new title[200],sub[160],action[80],q[500],c=LWCampChoice[p];
    if(c<0||c>2)c=0;
    switch(page) {
        case 23:{
            TerminalHeader(p,"Живой мир");
            TerminalCard(p,0,"Поселения","Склад, жители и проекты","lwpage:24");
            TerminalCard(p,1,"Журнал кампании",LWStoryNames[LWStoryPhase],"lwpage:30");
            TerminalCard(p,2,"Вылазки в здания","Больница, магазин, склад, бункер","lwpage:31");
            TerminalCard(p,3,"Таланты","Медик, механик, разведчик, строитель","lwpage:33");
            TerminalCard(p,4,"Движение орд","Угрозы и оборона","lwpage:38");
            TerminalCard(p,5,"Районы","Захвати и укрепи территорию","page:19");
            TerminalCard(p,6,"Радиозадания","Найди выживших и помоги им","page:17");
            TerminalCard(p,7,"Эвакуация","Подготовь эвакуацию","page:18");
            if(LivingCanEdit(p))TerminalCard(p,8,"Редактор мира","Хозяин меняет мир","lwpage:34");
            TerminalCard(p,9,"Правила мира","Сложность и выживание","/world");
            TerminalCard(p,10,"Доска отряда","Шесть общих заданий и награды лагерю","page:45");
        }
        case 24:{
            TerminalHeader(p,"Поселения · выбери лагерь");
            for(new camp;camp<3;camp++){
                format(sub,sizeof sub,"Уровень %d · защита %d · дух %d",LWTier[camp],LWDefense[camp],LWMorale[camp]);
                format(action,sizeof action,"lwcamp:%d",camp);
                TerminalCard(p,camp,CampNames[camp],sub,action);
            }
        }
        case 25:{
            format(title,sizeof title,"%s · уровень %d",CampNames[c],LWTier[c]);
            TerminalHeader(p,title);
            TerminalCard(p,0,"Общие припасы","Пополнить общий запас","lwpage:26");
            TerminalCard(p,1,"Жители","Принять, поручить, забрать","lwpage:27");
            format(sub,sizeof sub,"Дерево %d · лом %d · детали %d",5*(LWTier[c]+1),4*(LWTier[c]+1),2*(LWTier[c]+1));
            TerminalCard(p,2,"Улучшить лагерь",sub,"lwupgrade");
            TerminalCard(p,3,"Статус проекта","Работа идёт, пока в лагере есть игрок","lwproject");
            TerminalCard(p,4,"Услуги лагеря","Припасы, медик, мастерская","page:14");
            TerminalCard(p,5,"Другие поселения","Выбери другой лагерь","lwpage:24");
            format(sub,sizeof sub,"Ворота %d%% · освещение %s",CampIntegrity[c],CampLit[c]?"есть":"нет");
            TerminalCard(p,6,"Ворота и работы",sub,"page:45");
        }
        case 26:{
            TerminalHeader(p,"Выбери предмет для общего запаса");
            for(new item;item<12;item++){
                format(title,sizeof title,"%s",ItemLabels[item]);
                for(new j;title[j];j++)if(title[j]>='a'&&title[j]<='z')title[j]-=32;
                format(sub,sizeof sub,"На складе %d/500 · в сумке %d",LivingStock(c,item),ItemQty(p,item));
                format(action,sizeof action,"lwdonate:%d",item);
                TerminalCard(p,item,title,sub,action);
            }
        }
        case 27:{
            TerminalHeader(p,"Жители · задания требуют еды и воды");
            format(q,sizeof q,"SELECT id,job,remaining,ready FROM lws_residents WHERE camp=%d ORDER BY id LIMIT 10;",c);
            new DBResult:r=DB_ExecuteQuery(Database,q);
            if(r){
                for(new row,n=DB_GetRowCount(r);row<n;row++){
                    format(title,sizeof title,"Житель №%d",DB_GetFieldInt(r,0));
                    format(sub,sizeof sub,"Задание %d · %d сек · %s",DB_GetFieldInt(r,1),DB_GetFieldInt(r,2),DB_GetFieldInt(r,3)?"Готово":"В работе или свободен");
                    format(action,sizeof action,"lwworker:%d",DB_GetFieldInt(r,0));
                    TerminalCard(p,row,title,sub,action);
                    DB_SelectNextRow(r);
                }
                DB_FreeResultSet(r);
            }
            TerminalCard(p,10,"Принять выжившего","2 еды и 2 воды со склада","lwrecruit");
            TerminalCard(p,11,"Назад в поселение","Проекты и общий запас","lwpage:25");
        }
        case 28:{
            TerminalHeader(p,"Поручение для жителя");
            TerminalCard(p,0,"Искать припасы","1 еда и 1 вода · принесёт лом","lwjob:1");
            TerminalCard(p,1,"Выращивать еду","1 еда и 1 вода · принесёт урожай","lwjob:2");
            TerminalCard(p,2,"Охранять","1 еда и 1 вода · укрепит оборону","lwjob:3");
            TerminalCard(p,3,"Подготовить лекарства","1 еда и 1 вода · сделает бинты","lwjob:4");
            TerminalCard(p,4,"Забрать результат","Награда за готовое задание","lwcollect");
        }
        case 30:{
            format(title,sizeof title,"Кампания · глава %d из 6",LWStoryPhase<6?LWStoryPhase+1:6);
            TerminalHeader(p,title);
            TabletObjective(p,sub,sizeof sub);
            TerminalCard(p,0,LWStoryNames[LWStoryPhase],sub,"track:objective");
            TerminalCard(p,1,"Поселения","Развивай свой лагерь","lwpage:24");
            TerminalCard(p,2,"Вылазка в бункер","Найди сведения во всех ящиках","lwraid:3");
            TerminalCard(p,3,"Районы","Удержи два укреплённых района","page:19");
            TerminalCard(p,4,"Запустить конвой","Глава 5 · старт в Коммерсе","lwconvoy");
            TerminalCard(p,5,"Маршрут конвоя","Отметить следующую точку","lwconvoyroute");
            TerminalCard(p,6,"Эвакуация","Завершить кампанию команды","page:18");
        }
        case 31:{
            TerminalHeader(p,"Вылазки · подойди ко входу");
            for(new site;site<4;site++){
                format(q,sizeof q,"SELECT remaining,cooldown FROM lws_raids WHERE id=%d;",site);
                new DBResult:r=DB_ExecuteQuery(Database,q);
                if(r){
                    format(sub,sizeof sub,"Осталось %d с · до сброса %d с",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1));
                    DB_FreeResultSet(r);
                }
                format(action,sizeof action,"lwraid:%d",site);
                TerminalCard(p,site,LWRaidNames[site],sub,action);
            }
            if(RaidCurrent(p)>=0)TerminalCard(p,5,"Покинуть вылазку","Вернись к выходу","lwraidexit");
        }
        case 32:{
            new site=LWChoice[p];
            if(site<0||site>=4)site=0;
            TerminalHeader(p,LWRaidNames[site]);
            TerminalCard(p,0,"Отметить вход","Показать на радаре","lwraidroute");
            TerminalCard(p,1,"Войти в здание","Подойди пешком ко входу","lwraidenter");
            if(RaidCurrent(p)>=0){
                TerminalCard(p,2,"Вскрыть дверь","Подойди к двери с отмычкой","lwraidunlock");
                TerminalCard(p,3,"Выйти из здания","Подойди к выходу","lwraidexit");
            }
        }
        case 33:{
            TerminalHeader(p,"Таланты · 1 очко за 100 опыта");
            new names[4][]={
                "Медик","Механик","Разведчик","Строитель"
            }
            ;
            for(new k;k<4;k++){
                format(sub,sizeof sub,"Ранг %d/3 · улучшай в лагере",LivingRank(p,k));
                format(action,sizeof action,"lwperk:%d",k);
                TerminalCard(p,k,names[k],sub,action);
            }
        }
        case 34:{
            TerminalHeader(p,"Редактор мира хозяина");
            if(LivingCanEdit(p)){
                TerminalCard(p,0,"Поставить объект","Размести, поверни и сохрани","lwpage:35");
                TerminalCard(p,1,"Поставить машину","Без хозяина · нужен ключ","lwcar:400");
                TerminalCard(p,2,"Поставить мотоцикл","Санчес · нужен ключ","lwcar:468");
                TerminalCard(p,3,"Поставить фургон","Буррито · нужен ключ","lwcar:482");
                TerminalCard(p,4,"Поставить убежище","Безопасная зона и точка появления","lwrefuge");
                TerminalCard(p,5,"Поставить зону заражения","Опасная зона на 50 метров","lwzone");
                TerminalCard(p,6,"Размещённые объекты","Переместить или удалить","lweditlist:0");
            }
        }
        case 35:{
            TerminalHeader(p,"Выбери объект и отрегулируй положение");
            if(LivingCanEdit(p))for(new k;k<12;k++){
                format(action,sizeof action,"lwprop:%d",k);
                TerminalCard(p,k,LWPaletteNames[k],"До сохранения видишь только ты",action);
            }
        }
        case 36:{
            TerminalHeader(p,"Редактор · объекты мира");
            if(LivingCanEdit(p)){
                format(q,sizeof q,"SELECT id,kind,model,revision FROM lws_edits WHERE deleted=0 ORDER BY id DESC LIMIT 10 OFFSET %d;",LWOffset[p]);
                new DBResult:r=DB_ExecuteQuery(Database,q);
                if(r){
                    for(new row,n=DB_GetRowCount(r);row<n;row++){
                        format(title,sizeof title,"Объект №%d · тип %d",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1));
                        format(sub,sizeof sub,"Модель %d · версия %d",DB_GetFieldInt(r,2),DB_GetFieldInt(r,3));
                        format(action,sizeof action,"lwedit:%d",DB_GetFieldInt(r,0));
                        TerminalCard(p,row,title,sub,action);
                        DB_SelectNextRow(r);
                    }
                    DB_FreeResultSet(r);
                }
                format(action,sizeof action,"lweditlist:%d",LWOffset[p]>9?LWOffset[p]-10:0);
                TerminalCard(p,10,"Назад","Предыдущие десять объектов",action);
                format(action,sizeof action,"lweditlist:%d",LWOffset[p]+10);
                TerminalCard(p,11,"Далее","Следующие десять объектов",action);
            }
        }
        case 37:{
            TerminalHeader(p,"Правка объекта · личные машины защищены");
            if(LivingCanEdit(p)){
                TerminalCard(p,0,"Переместить сюда","Доступно для объектов, кроме машин","lweditmove");
                TerminalCard(p,1,"Удалить","Потребуется подтверждение","lweditconfirm");
            }
        }
        case 38:{
            TerminalHeader(p,"Движение орд");
            for(new h;h<3;h++){
                format(q,sizeof q,"SELECT state,remaining,strength,kills FROM lws_hordes WHERE id=%d;",h);
                new DBResult:r=DB_ExecuteQuery(Database,q);
                if(r){
                    format(title,sizeof title,"Орда %d · состояние %d",h+1,DB_GetFieldInt(r,0));
                    format(sub,sizeof sub,"%d сек · убито %d из %d",DB_GetFieldInt(r,1),DB_GetFieldInt(r,3),DB_GetFieldInt(r,2));
                    DB_FreeResultSet(r);
                }
                format(action,sizeof action,"lwhorde:%d",h);
                TerminalCard(p,h,title,sub,action);
            }
            TerminalCard(p,4,"Оборона лагеря","Охрана, ремонт и развитие","lwpage:24");
        }
        case 39:{
            TerminalHeader(p,"Подтверди удаление объекта");
            TerminalCard(p,0,"Удалить объект","Будет удалён выбранный объект","lweditdelete");
            TerminalCard(p,1,"Отмена","Вернуться без изменений","lwpage:36");
        }
        case 40:{
            TerminalHeader(p,"Действия в вылазке");
            new target=InteractionID[p];
            if(target==5)TerminalCard(p,0,"Выйти из здания","Добыча останется у тебя","lwraidexit");
            else if(target==6)TerminalCard(p,0,"Выйти через служебную дверь","Вернуться на улицу с другой стороны","lwraidservice");
            else if(target==0){
                format(sub,sizeof sub,"Нужна 1 отмычка · есть %d",LockpickCount(p));
                TerminalCard(p,0,"Вскрыть дверь",sub,"lwraidunlock");
            }
            else {
                format(action,sizeof action,"lwraidsearch:%d",target-1);
                TerminalCard(p,0,"Обыскать контейнер","Оставайся рядом до конца обыска",action);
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
        RussianDialog(p,LW_INPUT_DIALOG,DIALOG_STYLE_INPUT,"Пополнение запасов","Введи число от 1 до 20. Склад вмещает 500 предметов каждого вида.\nИз рюкзака спишется только принятая складом передача.","Передать","Отмена");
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
        new q[240],text[360];
        format(q,sizeof q,"SELECT tier,project,remaining,defense,morale FROM lws_camps WHERE id=%d;",c);
        new DBResult:r=DB_ExecuteQuery(Database,q);
        if(r){
            format(text,sizeof text,"Уровень: %d\nЦель проекта: %d\nОсталось: %d сек\nЗащита: %d\nБоевой дух: %d\nПроект приостанавливается, когда лагерь пуст.",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1),DB_GetFieldInt(r,2),DB_GetFieldInt(r,3),DB_GetFieldInt(r,4));
            DB_FreeResultSet(r);
            TerminalClose(p);
            RussianDialog(p,HELP_PAGE_DIALOG,DIALOG_STYLE_MSGBOX,"Поселение",text,"Закрыть","");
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
    if(!strcmp(action,"lwraidexit") || !strcmp(action,"lwraidservice")){
        TerminalClose(p);
        Message(p,RaidExit(p,false,!strcmp(action,"lwraidservice")));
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
