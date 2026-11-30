// A persisted 15-minute weather cycle makes rain collectors useful on a private server.
new ClimateStep,ClimateDue;
new const ClimateWeather[4]={10,9,8,10};
stock bool:LoadClimate() {
    if(!SQL("INSERT OR IGNORE INTO world_state(key,value) VALUES('climate_step','0'),('climate_due','0');")) return false;
    ClimateStep=Scalar("SELECT CAST(value AS INTEGER) FROM world_state WHERE key='climate_step';");ClimateDue=Scalar("SELECT CAST(value AS INTEGER) FROM world_state WHERE key='climate_due';");
    if(ClimateStep<0 || ClimateStep>3 || ClimateDue<0) {FailClosed("climate state bounds");return false;}
    if(!ClimateDue) {ClimateDue=gettime()+900;new q[180];format(q,sizeof q,"UPDATE world_state SET value='%d' WHERE key='climate_due';",ClimateDue);if(!SQL(q)) return false;}
    SetWeather(ClimateWeather[ClimateStep]);return true;
}
stock bool:TickClimate() {
    if(ClimateDue>gettime()) return true;
    new step=(ClimateStep+1)%4,due=gettime()+900,q[240];if(!SQL("BEGIN IMMEDIATE;")) return false;
    format(q,sizeof q,"UPDATE world_state SET value='%d' WHERE key='climate_step';",step);if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE world_state SET value='%d' WHERE key='climate_due';",due);if(!SQL(q) || !SQL("COMMIT;")) return Rollback();ClimateStep=step;ClimateDue=due;SetWeather(ClimateWeather[step]);return true;
}
