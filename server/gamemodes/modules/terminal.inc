// Native open.mp interface: no browser, CEF or command entry required.
#define TERMINAL_PARTS 105
#define TERMINAL_INPUT 6200
#define TERMINAL_LIST 6201
new PlayerText:TerminalDraw[MAX_PLAYERS][TERMINAL_PARTS];
new bool:TerminalOpen[MAX_PLAYERS];
new TerminalDepth[MAX_PLAYERS],TerminalHistory[MAX_PLAYERS][8];
new bool:TerminalReturning[MAX_PLAYERS];
new TerminalPage[MAX_PLAYERS],TerminalItem[MAX_PLAYERS],TerminalRows[MAX_PLAYERS];
new TerminalAction[MAX_PLAYERS][12][80],TerminalPrompt[MAX_PLAYERS][80];
new TerminalInputKind[MAX_PLAYERS],TerminalPeerAction[MAX_PLAYERS][24];
new TerminalListTitle[MAX_PLAYERS][144];
new TerminalListLabel[MAX_PLAYERS][12][144],TerminalListDetail[MAX_PLAYERS][12][176];
new TerminalListCount[MAX_PLAYERS],TerminalListRow[MAX_PLAYERS][20];
new TerminalPeerID[MAX_PLAYERS][12],TerminalPeerGen[MAX_PLAYERS][12];
#include "tablet.inc"
#include "field_menu.inc"
#include "night_menu.inc"
#include "regional_menu.inc"
#include "vehicle_field_menu.inc"
#include "workshop_menu.inc"
stock bool:IsTerminalOpen(playerid) {return TerminalOpen[playerid];}
stock TerminalClose(playerid,bool:cursor=true) {
    if(TerminalOpen[playerid]) {
        TerminalOpen[playerid]=false;
        if(RichInterface[playerid]) {
            for(new i;i<TERMINAL_PARTS;i++) if(IsValidPlayerTextDraw(playerid,TerminalDraw[playerid][i])) PlayerTextDrawDestroy(playerid,TerminalDraw[playerid][i]);
            if(cursor) CancelSelectTextDraw(playerid);
        } else if(cursor && GetPlayerDialogID(playerid)==TERMINAL_LIST) {
            ShowPlayerDialog(playerid,-1,DIALOG_STYLE_MSGBOX,"","","","");
        }
        if(HUDReady[playerid] && cursor) HudUpdate(playerid);
    }
    return 1;
}
stock TerminalCard(playerid,row,const title[],const subtitle[],const action[]) {
    if(row<0 || row>=12) return 0;
    format(TerminalAction[playerid][row],80,"%s",action);
    if(row>=TerminalRows[playerid]) TerminalRows[playerid]=row+1;
    if(!RichInterface[playerid]) {
        format(TerminalListLabel[playerid][row],144,"%s",title);
        format(TerminalListDetail[playerid][row],176,"%s",subtitle);
        return 1;
    }
    new i=6+row*3,Float:x=52.0+float(row%3)*181.0,Float:y=122.0+float(row/3)*57.0, Float:width=172.0, Float:height=49.0;
    if(TerminalPage[playerid]==TABLET_MAP_PAGE) {
        x=321.0+float(row%2)*133.0;
        y=122.0+float(row/2)*56.0;
        width=126.0;
    }
    if(TerminalPage[playerid]==22) {
        x=159.0+float(row%2)*165.0;
        y=124.0+float(row/2)*40.0;
        width=158.0;
        height=37.0;
    }
    new color=row%2?0x26323CFF:0x202B34FF;
    if(TerminalPage[playerid]==0 && row==0) color=0x654827FF;
    if(TerminalPage[playerid]==CAMP_ARMORY_PAGE && row>=1) color=0x253A36FF;
    TerminalDraw[playerid][i]=HudSprite(playerid,x,y,width,height,color);
    PlayerTextDrawSetSelectable(playerid,TerminalDraw[playerid][i],true);
    new clip=floatround(width)-18;
    TerminalDraw[playerid][i+1]=HudMenuLabel(playerid,x+9.0,y+7.0,title,0.22,clip);
    TerminalDraw[playerid][i+2]=HudMenuLabel(playerid,x+9.0,y+20.0,subtitle,0.15,clip,TerminalPage[playerid]!=22);
    PlayerTextDrawColour(playerid,TerminalDraw[playerid][i+2],0xBCC9C9FF);
    return 1;
}
stock CampArmoryCards(p) {
    new title[100];format(title,sizeof title,"Оружейная · $%d",Cash[p]);
    TerminalHeader(p,title);
    if(!CampArmoryNear(p)) TerminalCard(p,0,"Найти торговца","Покупка доступна рядом с торговцем лагеря","arms:route");
    for(new offer;offer<sizeof ArmoryOffers;offer++) {
        new ammo,detail[160],action[32],weapon=ArmoryOffers[offer][ARM_WEAPON];
        new owned=ArmoryOwned(p,_:GetWeaponSlot(WEAPON:weapon),ammo);
        if(owned==weapon) format(detail,sizeof detail,"+%d патронов за $%d · сейчас %d",ArmoryOffers[offer][ARM_AMMO],ArmoryOffers[offer][ARM_REFILL],ammo);
        else if(owned>0) format(detail,sizeof detail,"Ячейка занята другим оружием");
        else format(detail,sizeof detail,"Купить за $%d · %d патронов",ArmoryOffers[offer][ARM_PRICE],ArmoryOffers[offer][ARM_AMMO]);
        format(action,sizeof action,"arms:buy:%d",offer);
        TerminalCard(p,offer+1,ArmoryNames[offer],detail,action);
    }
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
    if(!RichInterface[playerid]) {
        format(TerminalListTitle[playerid],144,"%s",title);
        return 1;
    }
    new bool:context=TerminalPage[playerid]==22;
    new Float:left=context?142.0:36.0,Float:width=context?356.0:568.0,Float:indent=left+17.0;
    TerminalDraw[playerid][0]=HudSprite(playerid,left,45.0,width,349.0,0x11181FFF);
    TerminalDraw[playerid][1]=HudSprite(playerid,left,45.0,width,2.0,0xDAA46DFF);
    TerminalDraw[playerid][2]=HudLabel(playerid,indent,59.0,context?"Действия рядом":"Полевой планшет",0.29,false,true);
    TerminalDraw[playerid][55]=HudSprite(playerid,left,97.0,width,1.0,0x33434AFF);
    TerminalDraw[playerid][3]=HudLabel(playerid,indent,103.0,title,0.22);
    new line[220];
    format(line,sizeof line,"Сытость %d    Вода %d    Заражение %d    Деньги $%d",HudPercent(Hunger[playerid]),HudPercent(Thirst[playerid]),HudPercent(Infection[playerid]),Cash[playerid]);
    TerminalDraw[playerid][4]=HudLabel(playerid,indent,346.0,line,0.17);
    if(TerminalPage[playerid]!=22) {
        new const tabs[][]={"Рюкзак","Карта","Команда","Транспорт","Журнал"};
        new const pages[]={1,TABLET_MAP_PAGE,6,3,30};
        for(new t;t<sizeof tabs;t++) {
            new Float:x=53.0+float(t)*109.0, i=45+2*t;
            TerminalDraw[playerid][i]=HudSprite(playerid,x,78.0,102.0,18.0,TerminalPage[playerid]==pages[t]?0x634B31FF:0x27353DFF);
            PlayerTextDrawSetSelectable(playerid,TerminalDraw[playerid][i],true);
            TerminalDraw[playerid][i+1]=HudLabel(playerid,x+6.0,80.0,tabs[t],0.17);
        }
    }
    TerminalDraw[playerid][5]=HudLabel(playerid,indent,366.0,"Esc — закрыть",0.17);
    TerminalDraw[playerid][42]=HudSprite(playerid,context?296.0:418.0,362.0,80.0,23.0,0x2D3D46FF);
    PlayerTextDrawSetSelectable(playerid,TerminalDraw[playerid][42],true);
    TerminalDraw[playerid][43]=HudLabel(playerid,context?308.0:430.0,367.0,TerminalDepth[playerid]?"Назад":"Главная",0.23);
    new Float:closeX=context?380.0:508.0;
    TerminalDraw[playerid][44]=HudSprite(playerid,closeX,362.0,80.0,23.0,0x60482FFF);
    PlayerTextDrawSetSelectable(playerid,TerminalDraw[playerid][44],true);
    TerminalDraw[playerid][104]=HudLabel(playerid,closeX+8.0,367.0,"Закрыть",0.20);
    return 1;
}
stock ShowTerminalList(p) {
    new body[4096],line[360],title[144],count;
    if(TerminalPage[p]==0) {
        format(title,sizeof title,"Еда %d%%  ·  Вода %d%%  ·  Заражение %d%%",HudPercent(Hunger[p]),HudPercent(Thirst[p]),HudPercent(Infection[p]));
        format(body,sizeof body,"Раздел / действие\t%s",TerminalListTitle[p]);
    } else {
        format(title,sizeof title,"%s",TerminalListTitle[p]);
        format(body,sizeof body,"Действие\tПодробности");
    }
    new first;
    if(TerminalPage[p]==0) {
        format(line,sizeof line,"\n%s\t%s",TerminalListLabel[p][0],TerminalListDetail[p][0]);
        strcat(body,line,sizeof body);
        TerminalListRow[p][count++]=0;
        first=1;
        strcat(body,"\nРюкзак\tПредметы и склад\nКоманда\tПомощь, роли и радио\nТранспорт\tДействия с машиной рядом",sizeof body);
        TerminalListRow[p][count++]=-2;
        TerminalListRow[p][count++]=-7;
        TerminalListRow[p][count++]=-4;
    }
    for(new row=first;row<TerminalRows[p];row++) {
        if(!TerminalAction[p][row][0]) continue;
        format(line,sizeof line,"\n%s\t%s",TerminalListLabel[p][row],TerminalListDetail[p][row]);
        strcat(body,line,sizeof body);
        TerminalListRow[p][count++]=row;
    }
    if(TerminalPage[p]!=0) {
        if(TerminalDepth[p]) strcat(body,"\nНазад\tВернуться на предыдущий экран",sizeof body);
        else strcat(body,"\nГлавная\tВернуться к разделам планшета",sizeof body);
        TerminalListRow[p][count++]=TerminalDepth[p]?-91:-1;
    }
    TerminalListCount[p]=count;
    if(RussianDialog(p,TERMINAL_LIST,DIALOG_STYLE_TABLIST_HEADERS,title,body,"Выбрать","Закрыть")) return 1;
    TerminalClose(p);
    RussianChat(p,BAD,"Не удалось открыть планшет. Нажми M ещё раз.");
    return 0;
}
stock TerminalBack(p) {
    if(!TerminalDepth[p]) return TerminalShow(p);
    new page=TerminalHistory[p][--TerminalDepth[p]];
    TerminalReturning[p]=true;
    new shown=TerminalShow(p,page);
    TerminalReturning[p]=false;
    return shown;
}
stock TerminalListResponse(p,dialogid,response,listitem) {
    if(dialogid!=TERMINAL_LIST) return 0;
    if(!TerminalOpen[p] || RichInterface[p] || !Auth[p] || !Spawned[p] || !Healthy) return 1;
    if(!response || listitem<0 || listitem>=TerminalListCount[p]) return TerminalClose(p);
    new row=TerminalListRow[p][listitem];
    if(row==-91) return TerminalBack(p);
    if(row<0) {
        InteractionReset(p);
        return TerminalShow(p,-row-1);
    }
    TerminalChoose(p,row);
    // Some actions report an error without opening another page.
    if(TerminalOpen[p] && GetPlayerDialogID(p)!=TERMINAL_LIST) TerminalClose(p);
    return 1;
}
stock TerminalShow(playerid,page=0) {
    if(!Healthy || !Auth[playerid] || !Spawned[playerid]) return 0;
    if(WVehicle[playerid]) {ShowWorkshop(playerid);return 1;}
    EditorCancel(playerid);LWInputKind[playerid]=0;
    TerminalInputKind[playerid]=0;
    if(page==0 || (page>=FIELD_INTRO_PAGE && page<=NIGHT_PAGE)) InteractionReset(playerid);
    if(page==0 || !TerminalOpen[playerid]) TerminalDepth[playerid]=0;
    else if(!TerminalReturning[playerid] && TerminalPage[playerid]!=page && TerminalDepth[playerid]<sizeof TerminalHistory[]) {
        TerminalHistory[playerid][TerminalDepth[playerid]++]=TerminalPage[playerid];
    }
    TerminalPage[playerid]=page;
    switch(page) {
        case ARCH_MAP_PAGE: {
            TerminalHeader(playerid,"Ориентиры районов");
            new const details[][]={"Дворы и наблюдательные посты","Краны и контейнерные площадки",
                "Мотели и выгоревшие вывески","Мачты связи и посты","Лесопилка и просеки"};
            for(new c;c<sizeof ArchitectureRoute;c++) {
                new action[22];format(action,sizeof action,"arch:%d",c);
                TerminalCard(playerid,c,ArchitectureRouteName[c],details[c],action);
            }
        }
        case GROVE_SCENE_PAGE: {
            TerminalHeader(playerid,"Улицы Гроув");
            for(new stop;stop<sizeof GroveStops;stop++) {
                new action[28];format(action,sizeof action,"street:grove:%d",stop);
                TerminalCard(playerid,stop,GroveStopNames[stop],GroveStopDirections[stop],action);
            }
        }
        case CAMP_ARMORY_PAGE:CampArmoryCards(playerid);
        case 0: {
            TerminalHeader(playerid,LWStoryNames[LWStoryPhase]);
            new objective[160];TabletObjective(playerid,objective,sizeof objective);
            TerminalCard(playerid,0,"Что делать сейчас","Текущий шаг, маршрут и награда","page:44");
            TerminalCard(playerid,1,"Журнал кампании","Прогресс команды","page:30");
            format(objective,sizeof objective,"Ближайшее укрытие · %s",CampNames[TabletNearestCamp(playerid)]);
            TerminalCard(playerid,2,"Тактическая карта",objective,"page:41");
            TerminalCard(playerid,3,"Живой мир","Поселения, редактор, таланты","lwpage:23");
            TerminalCard(playerid,4,"Услуги лагеря","Припасы, оружие, медик и склад","page:14");
            TerminalCard(playerid,5,"Изготовление","Инструменты, ключи, рецепты","page:2");
            TerminalCard(playerid,6,"Здоровье","Раны и лечение","page:8");
            TerminalCard(playerid,7,"Стройки и питание","Баррикады и генератор","page:7");
            TerminalCard(playerid,8,"Машины пустоши","Гаражи, диагностика и вылазки за техникой","page:55");
            TerminalCard(playerid,9,"Интерфейс","Размер и вид индикаторов","page:42");
            TerminalCard(playerid,10,"Сохранить сейчас","Автосохранение включено","/save");
            TerminalCard(playerid,11,"Отметить цель кампании",objective,"track:objective");
        }
        case 1: {
            TerminalHeader(playerid,"Рюкзак · выбери предмет");
            for(new i;i<ITEMS;i++) {
                new title[64],sub[96],action[24];
                format(title,sizeof title,"%s",ItemLabels[i]);for(new j;title[j];j++) if(title[j]>='a' && title[j]<='z') title[j]-=32;
                format(sub,sizeof sub,"В рюкзаке: %d",ItemQty(playerid,i));format(action,sizeof action,"item:%d",i);
                TerminalCard(playerid,i,title,sub,action);
            }
        }
        case 2: {
            TerminalHeader(playerid,"Изготовление предметов");
            TerminalCard(playerid,0,"Бинт","2 ткани","/craft bandage");
            TerminalCard(playerid,1,"Шина","2 дерева и 1 ткань","/craft splint");
            TerminalCard(playerid,2,"Коктейль Молотова","Топливо, ткань, вода, верстак","/craft molotov");
            TerminalCard(playerid,3,"Бита","3 дерева, лом, инструменты и верстак","/craft bat");
            TerminalCard(playerid,4,"Отмычка","2 лома, деталь и инструменты в лагере","/lockpick craft");
            TerminalCard(playerid,5,"Ключ от машины","Требуется машина рядом","/keycraft");
        }
        case 3: {
            TerminalHeader(playerid,"Действия с машиной рядом");
            TerminalCard(playerid,0,"Двигатель","Завести или заглушить","/engine");
            TerminalCard(playerid,1,"Замок","Запереть или открыть","/lock");
            TerminalCard(playerid,2,"Заправить","Потратить топливо из рюкзака","/refuel");
            TerminalCard(playerid,3,"Починить","Нужны инструменты и детали","/repair");
            TerminalCard(playerid,4,"Тюнинг","Открыть мастерскую","/tune");
            TerminalCard(playerid,5,"Взломать","Нужна отмычка","/breakin");
            TerminalCard(playerid,6,"Сделать ключ","После взлома, если машину можно забрать","/keycraft");
            TerminalCard(playerid,7,"Сменить замки","Старые ключи перестанут работать","/rekey");
            TerminalCard(playerid,8,"Багажник","Выбери предмет в рюкзаке","page:1");
            TerminalCard(playerid,9,"Диагностика и права","Осмотр, ремонт, тюнинг и доступ","vf:nearest");
            TerminalCard(playerid,10,"Убрать в гараж","Выйди из своей машины в лагере","/garage store");
            TerminalCard(playerid,11,"Передать ключ","Выбери напарника рядом","peer:keys give");
        }
        case 4: {
            TerminalHeader(playerid,"Мой гараж · выбери машину");
            new q[300];format(q,sizeof q,"SELECT id,model,destroyed,COALESCE(parked,0) FROM vehicles LEFT JOIN vehicle_garage ON vehicle_garage.vehicle_id=id WHERE owner_id=%d ORDER BY id LIMIT 12;",Account[playerid]);
            new DBResult:r=DB_ExecuteQuery(Database,q);
            if(r) {
                for(new i,n=DB_GetRowCount(r);i<n;i++) {
                    new title[96],sub[128],action[32];format(title,sizeof title,"Машина №%d · модель %d",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1));
                    format(sub,sizeof sub,"%s",DB_GetFieldInt(r,2) ? "Разбита, можно восстановить":DB_GetFieldInt(r,3) ? "Припаркована в гараже":"В мире, можно отметить на карте");
                    format(action,sizeof action,"garage:%d",DB_GetFieldInt(r,0));TerminalCard(playerid,i,title,sub,action);DB_SelectNextRow(r);
                }
                DB_FreeResultSet(r);
            }
            if(!TerminalRows[playerid]) TerminalCard(playerid,0,"У тебя пока нет машины","Взломай замок и сделай ключ","page:3");
        }
        case 5: {
            TerminalHeader(playerid,"Карта · выбери место");
            TerminalCard(playerid,0,"Безопасные лагеря","Три основных убежища","page:16");
            for(new s;s<10;s++) {
                new title[96],sub[96],action[24];format(title,sizeof title,"%s",SiteNames[s]);
                for(new j;title[j];j++) if(title[j]>='a' && title[j]<='z') title[j]-=32;
                format(sub,sizeof sub,"Риск %d · поставить метку",SiteRisk[s]);format(action,sizeof action,"site:%d",s);TerminalCard(playerid,s+1,title,sub,action);
            }
            TerminalCard(playerid,11,"Обыскать место","Подойди к точке припасов","/search");
        }
        case 6: {
            TerminalHeader(playerid,"Помощь команде");
            TerminalCard(playerid,0,"Поднять напарника","Выбери раненого напарника","peer:aid revive");
            TerminalCard(playerid,1,"Перевязать напарника","Выбери напарника","peer:aid bandage");
            TerminalCard(playerid,2,"Нести","Перенести лежащего","peer:aid carry");
            TerminalCard(playerid,3,"Погрузить в машину","Перенести напарника в машину","peer:aid load");
            TerminalCard(playerid,4,"Опустить","Положить напарника на землю","/aid drop");
            TerminalCard(playerid,5,"Сообщение по радио","Ввести сообщение","input:radio");
            TerminalCard(playerid,6,"Выживший","Сменить роль в лагере","/role survivor");
            TerminalCard(playerid,7,"Медик","Сменить роль в лагере","/role medic");
            TerminalCard(playerid,8,"Механик","Сменить роль в лагере","/role mechanic");
            TerminalCard(playerid,9,"Разведчик","Сменить роль в лагере","/role scout");
            TerminalCard(playerid,10,"Метки отряда","Карта, предупреждения и просьба о помощи","page:51");
        }
        case 7: {
            TerminalHeader(playerid,"Строительство в лагере");
            TerminalCard(playerid,0,"Деревянная баррикада","Дерево, строй у убежища","/build wood");
            TerminalCard(playerid,1,"Металлическая баррикада","Лом, строй у убежища","/build metal");
            TerminalCard(playerid,2,"Генератор","Подключить питание лагеря","/generator build");
            TerminalCard(playerid,3,"Заправить генератор","Потратить топливо","/generator fuel");
            TerminalCard(playerid,4,"Переключатель питания","Включить или выключить","/generator toggle");
            TerminalCard(playerid,5,"Верстак","Для работы с оружием и машинами","/facility build bench");
            TerminalCard(playerid,6,"Водосборник","Собрать воду в лагере","/facility build water");
            TerminalCard(playerid,7,"Склад лагеря","Перенести предметы","page:1");
            TerminalCard(playerid,8,"Огород","Вырастить еду","/facility build garden");TerminalCard(playerid,9,"Ухаживать за грядками","Вырастить еду в лагере","/facility tend");TerminalCard(playerid,10,"Собрать урожай","Забрать готовую еду","/facility harvest garden");TerminalCard(playerid,11,"Собрать воду","Забрать воду из водосборника","/facility harvest water");
        }
        case 8: {
            TerminalHeader(playerid,"Лечение и припасы");
            TerminalCard(playerid,0,"Поесть","Потратить еду","/use food");TerminalCard(playerid,1,"Попить","Потратить воду","/use water");
            TerminalCard(playerid,2,"Аптечка","Восстановить здоровье","/use medkit");TerminalCard(playerid,3,"Бинт","Остановить кровотечение","/use bandage");
            TerminalCard(playerid,4,"Шина","Зафиксировать перелом","/use splint");TerminalCard(playerid,5,"Вакцина","Снять заражение","/use vaccine");
            TerminalCard(playerid,6,"Травмы","Посмотреть состояние","/wounds");TerminalCard(playerid,7,"Медик лагеря","$50 за лечение ран в лагере","page:14");
            TerminalCard(playerid,8,"Возродиться","Доступно через 15 секунд после ранения","confirm:giveup");
        }
        case 9: {
            TerminalHeader(playerid,"Мир и события");
            TerminalCard(playerid,0,"Район","Захват и точка возрождения","page:19");TerminalCard(playerid,1,"Задания по радио","Передатчик и задания","page:17");
            TerminalCard(playerid,2,"Эвакуация","Вывести команду","page:18");TerminalCard(playerid,3,"Событие мира","Текущая точка припасов","/event");
            TerminalCard(playerid,4,"Правила мира","Сложность и выживание","/world");TerminalCard(playerid,5,"Оставить рюкзак","Рюкзак останется в мире","/dropbag");
            TerminalCard(playerid,6,"Следы","Последние события поблизости","/traces");TerminalCard(playerid,7,"Навыки","Прогресс персонажа","/skills");
            TerminalCard(playerid,8,"Улучшение машины","Комплектующие и аккумуляторы","page:21");TerminalCard(playerid,9,"Забрать припасы события","Подойди к месту события","/event claim");TerminalCard(playerid,10,"Приманка","Установить шумовую приманку","/lure");TerminalCard(playerid,11,"Сигнализация лагеря","Включить или выключить сирену","/alarm");
        }
        case 10: {
            new title[128];format(title,sizeof title,"Рюкзак · %s",ItemLabels[TerminalItem[playerid]]);TerminalHeader(playerid,title);
            new action[80];format(action,sizeof action,"/use %s",ItemNames[TerminalItem[playerid]]);TerminalCard(playerid,0,"Использовать","Потратить один предмет",action);
            TerminalCard(playerid,1,"Положить на склад","Укажи количество в лагере","quantity:stash put");
            TerminalCard(playerid,2,"Взять со склада","Укажи количество в лагере","quantity:stash take");
            TerminalCard(playerid,3,"Положить в багажник","Укажи количество у машины","quantity:trunk put");
            TerminalCard(playerid,4,"Взять из багажника","Укажи количество у машины","quantity:trunk take");
            TerminalCard(playerid,5,"Назад в рюкзак","Выбрать другой предмет","page:1");
        }
        case 11: {
            new summary[155],lookup[550];
            format(lookup,sizeof lookup,"SELECT COALESCE(sum(qty),0),CAST(v.engine AS INTEGER),CAST(v.battery AS INTEGER),CAST(v.health AS INTEGER),g.parked,v.destroyed FROM vehicles v LEFT JOIN vehicle_cargo c ON c.vehicle_id=v.id JOIN vehicle_garage g ON g.vehicle_id=v.id WHERE v.id=%d AND v.owner_id=%d;",TerminalItem[playerid],Account[playerid]);
            new DBResult:vehicle=DB_ExecuteQuery(Database,lookup);
            if(vehicle && DB_GetRowCount(vehicle)>0) {
                format(summary,sizeof summary,"%s · груз %d · мотор %d%% · заряд %d%%",DB_GetFieldInt(vehicle,5)?"Разбита":DB_GetFieldInt(vehicle,4)?"В гараже":"На карте",
                    DB_GetFieldInt(vehicle,0),DB_GetFieldInt(vehicle,1),DB_GetFieldInt(vehicle,2));
            }
            if(vehicle) DB_FreeResultSet(vehicle);
            TerminalHeader(playerid,summary[0]?summary:"Действия с личной машиной");
            new action[64];format(action,sizeof action,"/garage get %d",TerminalItem[playerid]);TerminalCard(playerid,0,"Забрать машину","В лагере нужно свободное место",action);
            format(action,sizeof action,"/garage locate %d",TerminalItem[playerid]);TerminalCard(playerid,1,"Найти на карте","Поставить метку на машину",action);
            format(action,sizeof action,"/garage recover %d",TerminalItem[playerid]);format(TerminalPrompt[playerid],80,"%s",action);
            TerminalCard(playerid,2,"Восстановить машину","Требуется подтверждение","confirm:recover");
            TerminalCard(playerid,4,"Содержимое багажника","Посмотреть сохранённый список припасов","page:64");TerminalCard(playerid,3,"Вернуться в гараж","Выбрать другую машину","page:4");
        }
        case 12: {
            TerminalHeader(playerid,"Выбери напарника в сети");
            new row;
            for(new p;p<MAX_PLAYERS && row<12;p++) if(p!=playerid && Auth[p] && Spawned[p] && !IsPlayerNPC(p)) {
                new name[MAX_PLAYER_NAME],title[96],action[80];GetPlayerName(p,name,sizeof name);format(title,sizeof title,"%s [%d]",name,p);
                format(action,sizeof action,"/%s %d",TerminalPeerAction[playerid],p);TerminalPeerID[playerid][row]=p;TerminalPeerGen[playerid][row]=Generation[p];TerminalCard(playerid,row++,title,"Подойди к выбранному игроку",action);
            }
            if(!row) TerminalCard(playerid,0,"Напарников нет в сети","Пригласи друга в лаунчере","page:6");
        }
        case 13: {
            TerminalHeader(playerid,"Подтверди действие");
            TerminalCard(playerid,0,"Подтвердить","Выполнить выбранное действие",TerminalPrompt[playerid]);TerminalCard(playerid,1,"Отмена","Вернуться без изменений","page:0");
        }
        case 14: {
            TerminalHeader(playerid,"Лагерь · припасы и услуги");
            TerminalCard(playerid,0,"Магазин припасов","Еда, вода, лекарства, инструменты","page:15");
            TerminalCard(playerid,1,"Медик · $50","Лечит раны и травмы","medic");
            TerminalCard(playerid,2,"Общий склад","Выбери предмет для передачи","page:1");
            TerminalCard(playerid,3,"Стройки и питание","Баррикады, верстак, огород","page:7");
            TerminalCard(playerid,4,"Автомастерская","Для тюнинга нужно питание","/tune");
            TerminalCard(playerid,5,"Другие лагеря","Отметить маршрут","page:16");
            TerminalCard(playerid,6,"Электросеть лагерей","Отметить распредщит и посмотреть запас топлива","page:74");
            TerminalCard(playerid,7,"Оружие и патроны","Подойди к торговцу лагеря","page:77");
        }
        case 15: {
            TerminalHeader(playerid,"Лагерный магазин");
            TerminalCard(playerid,0,"Еда · $25","Восстановить сытость","/buy food");TerminalCard(playerid,1,"Вода · $10","Утолить жажду","/buy water");
            TerminalCard(playerid,2,"Аптечка · $50","Восстановить здоровье","/buy medkit");TerminalCard(playerid,3,"Бинт · $20","Остановить кровотечение","/buy bandage");
            TerminalCard(playerid,4,"Шина · $30","Помощь при переломе","/buy splint");TerminalCard(playerid,5,"Вакцина · $120","Снять заражение","/buy vaccine");
            TerminalCard(playerid,6,"Топливо · $40","Для генератора и машины","/buy fuel");TerminalCard(playerid,7,"Инструменты · $150","Ремонт и изготовление","/buy tools");
            TerminalCard(playerid,8,"Оружие и патроны","Посмотреть ассортимент","page:77");
        }
        case 16: {
            TerminalHeader(playerid,"Безопасные лагеря · выбери маршрут");
            TerminalCard(playerid,0,"Убежище Гроув","Лос-Сантос","camp:0");TerminalCard(playerid,1,"Энджел-Пайн","Сельская местность","camp:1");TerminalCard(playerid,2,"Форпост Вегаса","Лас-Вентурас","camp:2");
            TerminalCard(playerid,3,"Убрать маршрут","Снять текущую метку","/nav off");
        }
        case 17: {
            TerminalHeader(playerid,"Радиосеть и задания");
            TerminalCard(playerid,0,"Состояние","Передатчик и текущее задание","/radio");TerminalCard(playerid,1,"Починить передатчик","Подойди с деталями","/radio repair");TerminalCard(playerid,2,"Найти выживших","На месте радиосигнала","/radio search");TerminalCard(playerid,3,"Доставить","Завершить задание","/radio deliver");TerminalCard(playerid,4,"Написать команде","Отправить по радио","input:radio");TerminalCard(playerid,5,"Вернуться с группой","Доложить в убежище","/radio return");
        }
        case 18: {
            TerminalHeader(playerid,"Эвакуация команды");
            TerminalCard(playerid,0,"Состояние","Общий запас и время","/evac");TerminalCard(playerid,1,"Маршрут","Отметить место эвакуации","/nav evac");TerminalCard(playerid,2,"Передать еду","Пожертвовать одну порцию","/evac donate food 1");TerminalCard(playerid,3,"Передать воду","Пожертвовать одну воду","/evac donate water 1");TerminalCard(playerid,4,"Передать аптечку","Пожертвовать одну аптечку","/evac donate medkit 1");TerminalCard(playerid,5,"Передать топливо","Пожертвовать одну канистру","/evac donate fuel 1");TerminalCard(playerid,6,"Вызвать эвакуацию","После сбора припасов","/evac call");TerminalCard(playerid,7,"Присоединиться к эвакуации","Войти в текущую группу","/evac join");TerminalCard(playerid,8,"Сесть в вертолёт","На площадке эвакуации","/evac board");
        }
        case 19: {
            TerminalHeader(playerid,"Районы · выбери место");
            for(new d;d<3;d++) {
                new title[96],sub[128],action[24];format(title,sizeof title,"Район %d",d);format(sub,sizeof sub,"Угроза %d · защита %d",DistrictThreat[d],DistrictDefense[d]);format(action,sizeof action,"district:%d",d);TerminalCard(playerid,d,title,sub,action);
            }
        }
        case 20: {
            TerminalHeader(playerid,"Действия в районе");
            new action[64];format(action,sizeof action,"/district claim %d",TerminalItem[playerid]);TerminalCard(playerid,0,"Захватить район","Убери заражённых и принеси ресурсы",action);
            format(action,sizeof action,"/district defend %d",TerminalItem[playerid]);TerminalCard(playerid,1,"Укрепить","Нужны дерево и лом",action);
            format(action,sizeof action,"/district home %d",TerminalItem[playerid]);TerminalCard(playerid,2,"Сделать домом","Точка возрождения после смерти",action);
            format(action,sizeof action,"/district rest %d",TerminalItem[playerid]);TerminalCard(playerid,3,"Отдохнуть","Лечение за еду и воду",action);
        }
        case 21: {
            TerminalHeader(playerid,"Улучшения машины");
            TerminalCard(playerid,0,"Багажная полка","Увеличить вместимость","/upgrade rack");TerminalCard(playerid,1,"Радиатор","Улучшить охлаждение","/upgrade radiator");TerminalCard(playerid,2,"Глушитель","Снизить шум мотора","/upgrade muffler");TerminalCard(playerid,3,"Сделать аккумулятор","В мастерской с питанием","/battery craft");TerminalCard(playerid,4,"Зарядить аккумулятор","В мастерской с питанием","/battery charge");TerminalCard(playerid,5,"Установить аккумулятор","Нужен ключ от машины","/battery install");TerminalCard(playerid,6,"Снять аккумулятор","Снять с машины","/battery remove");TerminalCard(playerid,7,"Состояние аккумуляторов","Проверить заряд","/battery");
        }
        case 22:InteractionCards(playerid);
        case BLACKOUT_PAGE,BLACKOUT_ROUTES,BLACKOUT_POWER,BLACKOUT_LAMPS:BlackoutCards(playerid,page);
        case MOD_DEPOT_PAGE, MOD_GIVE_PAGE, MOD_PEER_PAGE, MOD_TRACK_PAGE, MOD_STATUS_PAGE:ModDepotCards(playerid,page);
        case TARGETS_PAGE:InteractionTargets(playerid);
        case GARAGE_FIELD_PAGE, CAR_FIELD_PAGE, CAR_BUILD_PAGE, CAR_BUILD_CONFIRM, CAR_FLEET_PAGE,
             CAR_EXPEDITION_PAGE, CAR_ROLES_PAGE, CAR_CREW_PAGE, CAR_ACCOUNT_PAGE, CAR_CARGO_PAGE:FieldCarCards(playerid,page);
        case FIELD_INTRO_PAGE:FieldIntroCards(playerid);
        case FIELD_BOARD_PAGE:FieldBoardCards(playerid);
        case FIELD_JOB_PAGE:FieldJobCards(playerid);
        case NIGHT_PAGE:NightCards(playerid);
        case REGION_PAGE, ROUTES_PAGE, INTEL_PAGE, SIGNALS_PAGE, QUICK_PAGE, REGION_HELP_PAGE:RegionalCards(playerid,page);
        case TABLET_MAP_PAGE:TabletMap(playerid);
        case TABLET_ROAD_PAGE:TabletRoadCacheList(playerid);
        case TABLET_PREF_PAGE: {
            TerminalHeader(playerid,"Настройка индикаторов");
            TerminalCard(playerid,0,"Компактные индикаторы","Еда — янтарная, вода — голубая, заражение — сиреневое","hud-pref:0");
            TerminalCard(playerid,1,"Крупные индикаторы","Крупный текст предупреждений","hud-pref:1");
            TerminalCard(playerid,2,"Постоянные индикаторы","Всегда видны сытость и жажда","hud-pref:2");
            TerminalCard(playerid,4,"Справочник выжившего","Управление, вылазки, машины","/help");
            TerminalCard(playerid,5,"Быстрые действия","Вода, бинт и фонарь","page:52");
            TerminalCard(playerid,6,"Индикаторы справа внизу","Настройка положения","hud-position:0");
            TerminalCard(playerid,7,"Индикаторы справа по центру","Настройка положения","hud-position:1");
            TerminalCard(playerid,8,"Индикаторы слева по центру","Настройка положения","hud-position:2");
            if(RichInterface[playerid]) TerminalCard(playerid,3,"Меню списком","Переключить на окна SA-MP","interface-list");
            else TerminalCard(playerid,9,"Включить графический интерфейс","Проверка клиентского модуля и кириллицы","interface-preview");
        }
        default:if(page>=23 && page<=40) LivingMenuCards(playerid,page);else return TerminalShow(playerid,0);
    }
    if(!RichInterface[playerid]) return ShowTerminalList(playerid);
    for(new i;i<TERMINAL_PARTS;i++) if(IsValidPlayerTextDraw(playerid,TerminalDraw[playerid][i])) PlayerTextDrawShow(playerid,TerminalDraw[playerid][i]);
    SelectTextDraw(playerid,0xE7B870FF);
    return 1;
}
stock TerminalChoose(playerid,row) {
    if(InteractionKind[playerid] && !InteractionValid(playerid)) {TerminalClose(playerid);InteractionReset(playerid);HudNotice(playerid,"Цель изменилась. Открой действия заново");return 0;}
    if(!TerminalOpen[playerid] || row<0 || row>=TerminalRows[playerid] || !TerminalAction[playerid][row][0]) return 0;
    if(TerminalPage[playerid]==12 && TerminalAction[playerid][row][0]=='/') {
        new peer=TerminalPeerID[playerid][row];
        if(!Auth[peer] || !Spawned[peer] || Generation[peer]!=TerminalPeerGen[playerid][row]) {HudNotice(playerid,"Игрок вышел. Выбери другого");return TerminalShow(playerid,12);}
    }
    new action[80];format(action,sizeof action,"%s",TerminalAction[playerid][row]);
    return TerminalDispatch(playerid,action);
}
stock TerminalDispatch(playerid,const action[]) {
    if(!strcmp(action,"arms:route")) {
        TerminalClose(playerid);InteractionReset(playerid);
        new camp=PlayerCamp(playerid);
        if(camp<0) return MarkCampEntrance(playerid,TabletNearestCamp(playerid));
        new Float:x,Float:y,Float:z;
        if(GetActorPos(CampActors[camp][0],x,y,z) && FieldWaypoint(playerid,x,y,z,3.5,"Торговец")) HudNotice(playerid,"Торговец отмечен. Рядом с ним нажми Alt → Оружие и патроны.");
        return 1;
    }
    if(!strfind(action,"arms:buy:")) {
        TerminalClose(playerid);InteractionReset(playerid);
        if(!CampArmoryNear(playerid)) return HudNotice(playerid,"Для покупки подойди к торговцу лагеря.");
        CampArmoryBuy(playerid,strval(action[9]));
        return 1;
    }
    if(!strcmp(action,"street:search")) {
        TerminalClose(playerid);InteractionReset(playerid);
        return StreetStart(playerid);
    }
    if(!strcmp(action,"gate-open")) {
        if(InteractionKind[playerid]!=10 || !InteractionValid(playerid)) return 0;
        new c=InteractionID[playerid];
        TerminalClose(playerid);InteractionReset(playerid);
        return CampGateRequest(playerid,c);
    }
    if(!strcmp(action,"infected-body")) {
        if(InteractionKind[playerid]!=11 || !InteractionValid(playerid)) return 0;
        new slot=InteractionID[playerid],serial=InteractionStamp[playerid];
        TerminalClose(playerid);InteractionReset(playerid);
        if(!InfectedBodyTake(playerid,slot,serial)) HudNotice(playerid,"Добыча уже забрана или рюкзак полон.");
        return 1;
    }
    if(!strcmp(action,"road-cache")) {
        if(InteractionKind[playerid]!=12 || !InteractionValid(playerid)) return 0;
        new slot=InteractionID[playerid];
        TerminalClose(playerid);InteractionReset(playerid);
        if(!TakeRoadCache(playerid,slot)) HudNotice(playerid,"Ящик недавно обыскали или рюкзак полон.");
        return 1;
    }
    if(!strcmp(action,"road:near")) {
        TerminalClose(playerid);
        return MarkNearestRoadCar(playerid);
    }
    if(BlackoutAction(playerid,action) || ModDepotAction(playerid,action) || FieldCarAction(playerid,action) || InteractionTargetAction(playerid,action) || RegionalAction(playerid,action) || NightMenuAction(playerid,action) || FieldMenuAction(playerid,action) ||
       TabletAction(playerid,action) || LivingMenuAction(playerid,action)) return 1;
    if(!strfind(action,"page:")) return TerminalShow(playerid,strval(action[5]));
    if(!strfind(action,"item:")) {TerminalItem[playerid]=strval(action[5]);return TerminalShow(playerid,10);}
    if(!strfind(action,"garage:")) {TerminalItem[playerid]=strval(action[7]);return TerminalShow(playerid,11);}
    if(!strfind(action,"peer:")) {format(TerminalPeerAction[playerid],24,"%s",action[5]);return TerminalShow(playerid,12);}
    if(!strcmp(action,"medic")) {TerminalClose(playerid);if(!DownUntil[playerid] && Healthy) Message(playerid,CampTreatment(playerid));return 1;}
    if(!strfind(action,"district:")) {TerminalItem[playerid]=strval(action[9]);return TerminalShow(playerid,20);}
    if(!strfind(action,"camp:")) {
        new c=strval(action[5]);TerminalClose(playerid);if(c<0 || c>=CAMP_COUNT) return 0;
        return MarkCampEntrance(playerid,c);
    }
    if(!strfind(action,"site:")) {
        new s=strval(action[5]);TerminalClose(playerid);if(s<0 || s>=10) return 0;
        FieldWaypoint(playerid,Sites[s][0],Sites[s][1],Sites[s][2],5.0);HudNotice(playerid,"Вылазка отмечена на радаре");return 1;
    }
    if(!strfind(action,"quantity:")) {
        format(TerminalPrompt[playerid],80,"/%s %s",action[9],ItemNames[TerminalItem[playerid]]);
        TerminalClose(playerid);TerminalInputKind[playerid]=2;
        return RussianDialog(playerid,TERMINAL_INPUT,DIALOG_STYLE_INPUT,"Количество","Сколько предметов перенести?\nВведи целое число от 1 до 999.","Перенести","Назад");
    }
    if(!strcmp(action,"input:radio")) {
        TerminalClose(playerid);TerminalInputKind[playerid]=1;
        return RussianDialog(playerid,TERMINAL_INPUT,DIALOG_STYLE_INPUT,"Радио команды","Напиши команде.\nБез передатчика дальность 300 м. Исправный передатчик покрывает всю карту.","Отправить","Назад");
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
    if(!TerminalOpen[playerid] || !RichInterface[playerid]) return 1;
    if(playertextid==TerminalDraw[playerid][42]) return TerminalBack(playerid);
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
    if(clickedid==INVALID_TEXT_DRAW && TerminalOpen[playerid] && RichInterface[playerid]) {TerminalClose(playerid,false);HudUpdate(playerid);}
    return 1;
}
