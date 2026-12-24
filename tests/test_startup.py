"""Static startup regression checks. These check source ordering, not real GPU/service behavior."""
from pathlib import Path
s=Path("source/main.cpp").read_text()
boot=Path("source/boot.cpp").read_text()
run=s.split("bool run(bool recovering,bool forceSystemFont)",1)[1].split("int main(){",1)[0]
assert run.index("Submitting first GPU Home frame") < run.index("First GPU frame submitted") < run.index("startup_.begin(readStartupPreferences)") < run.index("input();if(!running_)break;")
assert "ptmuInit()" not in run and "startBootLog()" not in run
assert "loadInt(" not in run and "loadKeys(" not in run and "loadModernFont()" not in run
assert "standardBattery_.begin(readStandardBattery)" in s and "standardBattery_.take(sample)" in s
assert "readStandardBattery(StandardBatterySample&" in s and "ptmuExit();" in s
assert "mkdir(Root" not in run and "startMediaScan(" not in run
assert "mcuRtcInit" not in s and "MCURTC_GetBatteryLevel" not in s
assert "gspLcdInit()" not in run and "mcuHwcInit()" not in run and "refreshStorage()" not in run
assert "mp4Texture_.init" not in run and "mediaTexture_.init" not in run
assert 'serviceAvailable("mcu::HWC")' in s and 'serviceAvailable("gsp::Lcd")' in s
assert 'srvIsServiceRegistered' in boot and 'render-pending-v11.txt' in boot
assert 'if(hidKeysHeld()&KEY_L)' in s and 'drawBootSplash' not in s+boot
assert "exactBattery_.begin(readExactBattery)" in s and "exactBattery_.take(measured)" in s
assert "if(!startupPending_&&!safeMode_&&statusTicks_>=2)" in s
assert "ExactFile" not in s and "exactEnabled_" not in s
assert "p.recovery=startBootLog()" in s and "p.favorites=loadKeys(FavesFile)" in s
assert "useModernFont_=false;lastClock_" in s
assert "bool recovering=(hidKeysHeld()&KEY_Y)!=0;" in s
assert "Optional font preview submitted" in s
assert "if(!startup_.take(p))return;" in s and "serviceStartup();" in run
assert "bool startupStopped=startup_.shutdown()" in run
assert "if(!startupPending_)return true" in s and "if(!preferencesReady())return;" in s
assert "if(startGames_&&!safeMode_&&!userInputSeen_" in s
trial=s.split("void toggleTypeface(){",1)[1].split("void finishFontTrial(",1)[0]
assert "fontTrial_=true" in trial and "useModernFont_=true" not in trial and "saveInt(FontFile,1)" not in trial
confirm=s.split("void finishFontTrial(",1)[1].split("void topFontTrial()",1)[0]
assert "!fontTrialSubmitted_&&accept" in confirm and "saveInt(FontFile,1)" in confirm
assert "if(fontTrial_)bottomFontTrial()" in s and "if(fontTrial_){status();topFontTrial();}" in s
assert "std::min<std::uint32_t>(bytes,128u*1024u)" in Path("source/music_tags.cpp").read_text()
assert "std::min<std::uint32_t>(remaining_,Frames*frameBytes)" in Path("source/wav_player.cpp").read_text()

assert "scanWait_=2" in run
assert "loadInt(PerformanceFile,1,0,1)" in s
assert "InstalledWorker installedWorker_" in s and "appsScan_.pump()" in s
assert "job.pump()" in s and "serviceInstalled(dt)" in run
assert "installedScan_.pump()" not in s
assert "warmupQueued_" not in s
assert "gameTab_==0?1u:gameTab_==1?16u:17u" in s
assert "cancelScans(" in s and "navigationIdleMs_>=30" in run
assert 'void bootPending(const char* stage){bootLog(stage);}' in boot
assert 'First Home frame already submitted; reading preferences' in boot
assert 'bootGuard("Loading optional DM Sans candidate")' in s
assert 'bootGuard("Scanning' not in s
assert "applyInstalledPacket(" in s and "publishAppsPartial()" in s
assert "titleVerified(e)" in s and "InstalledPacket::Snapshot" in s
assert "threadJoin(thread_,0)" in s and "threadJoin(thread_,150*1000*1000LL)" in s
assert 'appsScan_.readyCount()' in s
assert 'if(pageScanning()&&gameEntries().empty())' in s
assert 'if(recovering)forceSystemFont=true' in s
icon=s.split("void drawGameIcon(",1)[1].split("void topGames()",1)[0]
hero=s.split("void updateHero(",1)[1].split("void pumpArtwork()",1)[0]
assert "fopen(" not in icon and "fopen(" not in hero and "readJpegImage(" not in hero
assert "pumpArtwork()" in run
assert "readPreparedBackdrop(" not in hero
pump=s.split("void pumpArtwork()",1)[1].split("void openViewer(",1)[0]
reader=s.split("static void readHero(",1)[1].split("void clearArtworkCache()",1)[0]
assert reader.index("readPreparedBackdrop(")<reader.index("readJpegImage(")
assert "heroJob_.begin(readHero,heroPending_" in pump
assert "result.generation!=heroGeneration_" in s
assert "installedWorker_.busy()" in pump and "navigationIdleMs_>=200" in pump
assert "if(lowPower_)return;" in pump
games=s.split("void topGames()",1)[1].split("void topViewer()",1)[0]
assert "coverPlacement(400,205,400,240)" in games
assert "wideBackdropTexture_.draw(frame.x,frame.y,frame.w,frame.h)" in games
assert games.index("wideBackdropTexture_.draw")<games.rindex("status(GameTabs[gameTab_])")
assert "homeThemeHit(x,y)){setTheme(!light_)" in s
assert 'void status(const std::string& collection="")' in s
assert "batterySections(battery_)" in s
assert "saveLightTheme(ThemeFile,light_)" in s
assert "void rounded(" in s and "rounded(x+8,y,60,51" in s
assert "readJpegImage(" not in games and "readPreparedBackdrop(" not in games
assert "sdmc:/3ds" in Path("source/catalog_scan.cpp").read_text()

assert run.index("startup_.begin(readStartupPreferences)") < run.index("scanTool()")
assert run.index("startup_.begin(readStartupPreferences)") < run.index("transfer_.pump()")
native=Path("source/native_tools.cpp").read_text()
assert "ARCHIVE_USER_SAVEDATA" in native and "FS_OPEN_READ" in native
assert all(x not in native for x in ["FS_OPEN_WRITE","FSFILE_Write","FSUSER_DeleteFile","FSUSER_ControlArchive","ARCHIVE_SYSTEM_SAVEDATA"])
assert "homebrewLaunchContext" in native and 'pathWithin("sdmc:/3ds",executable)' in native
assert "store-demo:" in Path("Makefile").read_text()
assert "RECOVERY=1" in Path("Makefile").read_text()
assert Path("recovery/main.cpp").is_file()
print("PASS: source startup ordering, early interactive Home, asynchronous preferences and PTM battery, explicit System font, ARM fixes, independent cooperative catalogs and idle artwork")
