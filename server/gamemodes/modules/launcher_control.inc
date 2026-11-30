// Local, session-bound shutdown channel; no network RCON and no forced kill.
new LauncherSession[65];
forward LauncherControlTick();
stock LauncherControlInit() {
    if(!fexist("zs-launcher.session")) return 0;
    new File:file=fopen("zs-launcher.session",io_read);
    if(!file) return 0;
    fread(file,LauncherSession,sizeof LauncherSession);fclose(file);
    if(strlen(LauncherSession)!=64) { LauncherSession[0]=0;return 0; }
    new instance[65];SHA256_Hash(LauncherSession,"route",instance,sizeof instance);
    SetServerRule("coop_instance",instance);
    SetTimer("LauncherControlTick",250,true);
    return 1;
}
public LauncherControlTick() {
    if(!LauncherSession[0] || !fexist("zs-launcher.stop")) return 1;
    new value[66],File:file=fopen("zs-launcher.stop",io_read);
    if(!file) return 1;
    fread(file,value,sizeof value);fclose(file);
    if(strcmp(value,LauncherSession)) return 1;
    if(!Healthy || !Checkpoint()) {print("ZS STORAGE FAILURE: launcher shutdown checkpoint failed");return 0;}
    file=fopen("zs-launcher.stopped",io_write);
    if(file) {fwrite(file,LauncherSession);fclose(file);}
    print("ZS SHUTDOWN: checkpoint complete; graceful exit requested.");
    LauncherSession[0]=0;
    SendRconCommand("exit");
    return 1;
}
