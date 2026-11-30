new const Float:Sites[10][3]={{1350.0,-1640.0,13.5},{1160.0,-1340.0,13.6},{-1060.0,-1220.0,129.2},{-2160.0,-2415.0,30.6},{-2640.0,620.0,14.4},{-1680.0,80.0,3.5},{185.0,1790.0,17.6},{315.0,2490.0,16.5},{2200.0,1665.0,11.0},{1035.0,2130.0,10.8}};
new const SiteNames[10][]={"Commerce cache","LS Hospital","Flint farm","Angel Pine supplies","SF Hospital","Docks warehouse","Area 69 checkpoint","Desert military depot","LV city stores","LV industrial yard"};
new const SiteItems[10]={2,2,0,0,3,7,4,4,9,8};
new const SiteRisk[10]={1,1,1,1,2,2,3,3,2,2};
stock ShowExpeditions(playerid) {
    for(new s;s<10;s++) {
        new msg[144];format(msg,sizeof msg,"%d %s | risk %d | %s | %.0f %.0f %.1f",s,SiteNames[s],SiteRisk[s],ItemNames[SiteItems[s]],Sites[s][0],Sites[s][1],Sites[s][2]);SendClientMessage(playerid,COLOR,msg);
        SetPlayerMapIcon(playerid,s,Sites[s][0],Sites[s][1],Sites[s][2],SiteRisk[s]==3 ? 6:22,COLOR,MAPICON_GLOBAL);
    }
}
stock MarkExpeditions() {
    for(new s;s<10;s++) {new msg[100];format(msg,sizeof msg,"%s | risk %d | /search",SiteNames[s],SiteRisk[s]);Create3DTextLabel(msg,COLOR,Sites[s][0],Sites[s][1],Sites[s][2]+1.3,40.0,0);}
}
