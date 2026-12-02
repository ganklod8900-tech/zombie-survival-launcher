#define FIELD_REGIONS 5
enum { REGION_LS, REGION_SF, REGION_LV, REGION_DESERT, REGION_RURAL };
new const RegionNames[][]={"Лос-Сантос","Сан-Фиерро и доки","Лас-Вентурас","Пустыня и север","Лес и округа"};
new const RegionGuide[][]={
    "Городские переходы · медицина и ткань",
    "Портовые склады · детали и техника",
    "Широкие улицы · электроника и медицина",
    "Дальние перегоны · топливо и запчасти",
    "Грунтовки и лес · еда, вода, дерево"
};
new const RegionalNewNames[][]={
    "Перевалочный двор доков","Южная мастерская","Контрольная развилка",
    "Прибрежный обход","Пост у лесной дороги","Сервисный двор Энджел-Пайн",
    "Городской эвакопункт","Двор между кварталами","Северный карантинный пост",
    "Сервисный участок Вегаса","Пункт медицинского снабжения","Восточный блокпост",
    "Промышленная заправка","Пустынная развилка","Северная ремонтная станция",
    "Лесная стоянка","Просека","Западная ферма"
};
stock RegionAt(Float:x,Float:y) {
    if(x>=1100.0 && y>=690.0) return REGION_LV;
    if(x>=320.0 && y<=-650.0) return REGION_LS;
    if(y>=890.0 && x>=-1070.0) return REGION_DESERT;
    if(x<=-1500.0 && y>-1270.0 && y<1250.0) return REGION_SF;
    return REGION_RURAL;
}
stock RegionSiteName(site,name[],size) {
    if(site>=48 && site<48+sizeof RegionalNewNames) return format(name,size,"%s",RegionalNewNames[site-48]);
    switch(site) {
        case 2:return format(name,size,"Жилой коридор Гэнтона");
        case 4:return format(name,size,"Карантинный пост в центре");
        case 6:return format(name,size,"Больничное отделение");
        case 17:return format(name,size,"Северный подъезд к Энджел-Пайн");
        case 22:return format(name,size,"Склад в доках");
        case 23:return format(name,size,"Южный контрольный пункт");
        case 30:return format(name,size,"Пост у пустынного шоссе");
        case 31:return format(name,size,"Военный бункер");
        case 35:return format(name,size,"Эвакопункт Вегаса");
        case 44:return format(name,size,"Стоянка в округах");
    }
    return 0;
}
stock RegionCarModel(site,variant) {
    new const models[][6]={
        {401,546,418,475,422,468},{499,482,413,554,478,422},{400,489,546,482,418,401},
        {470,499,554,489,422,471},{478,422,543,468,478,400}
    };
    return models[RegionAt(WorldLocation[site][0],WorldLocation[site][1])][variant%6];
}
