// The tablet protocol is UTF-8. Stock SA-MP dialogs and chat use byte strings.
stock ToClientRussian(const input[], output[], capacity) {
    new j;
    for (new i; input[i] && j<capacity-1; i++) {
        new first=input[i], second=input[i+1];
        if(first==0xD0 && second>=0x90 && second<=0xBF) {output[j++]=second+0x30;i++;}
        else if(first==0xD1 && second>=0x80 && second<=0x8F) {output[j++]=second+0x70;i++;}
        else if(first==0xD0 && second==0x81) {output[j++]=0xA8;i++;}
        else if(first==0xD1 && second==0x91) {output[j++]=0xB8;i++;}
        else if(first==0xC2 && (second==0xB7 || second==0xB0 || second==0xAB || second==0xBB)) {output[j++]=second;i++;}
        else if(first==0xE2 && second==0x80 && input[i+2]>=0x93 && input[i+2]<=0x94) {output[j++]='-';i+=2;}
        else if(first==0xE2 && second==0x86 && input[i+2]==0x92) {output[j++]='>';i+=2;}
        else if(first==0xE2 && second==0x84 && input[i+2]==0x96) {output[j++]=0xB9;i+=2;}
        else output[j++]=first;
    }
    output[j]=0;
    return j;
}
stock bool:RussianDialog(playerid,dialogid,DIALOG_STYLE:style,const title[],const body[],const accept[],const back[]) {
    new t[120],b[4096],a[40],c[40];
    ToClientRussian(title,t,sizeof t);ToClientRussian(body,b,sizeof b);
    ToClientRussian(accept,a,sizeof a);ToClientRussian(back,c,sizeof c);
    return ShowPlayerDialog(playerid,dialogid,style,t,b,a,c);
}
stock bool:RussianChat(playerid,colour,const text[]) {
    new b[512];
    ToClientRussian(text,b,sizeof b);
    return SendClientMessage(playerid,colour,"%s",b);
}
stock Text3D:RussianLabel(const text[],colour,Float:x,Float:y,Float:z,Float:distance,world,bool:los=false) {
    new b[512];
    ToClientRussian(text,b,sizeof b);
    return Create3DTextLabel(b,colour,x,y,z,distance,world,los);
}

stock RussianBroadcast(colour,const text[]) {
    new b[512];
    ToClientRussian(text,b,sizeof b);
    return SendClientMessageToAll(colour,"%s",b);
}
