// App member methods for the on-demand, offline tools section.
    static constexpr int ToolRows=4;
    const char* toolTitle()const{
        switch(toolTab_){
        case ToolHub:return "Tools";case ToolTimer:return "Clock & timer";case ToolDiagnostics:return "Diagnostics";
        case ToolFiles:return "File manager";case ToolBackups:return "Save backups";case ToolRetro:return "Retro library";
        case ToolStore:return "Offline homebrew store";default:return "Choose emulator";
        }
    }
    const ToolItem* selectedTool()const{
        if(toolLoading_||toolItems_.empty()||toolCursor_.selected<0||toolCursor_.selected>=static_cast<int>(toolItems_.size()))return nullptr;
        return &toolItems_[toolCursor_.selected];
    }
    void requestToolScan(){toolLoading_=true;toolWait_=-1;toolConfirm_.clear();dirty_=true;}
    void openTool(int tab){
        if(transfer_.active())return;
        tools_=true;toolTab_=tab;toolCursor_={};toolItems_.clear();toolMessage_.clear();toolConfirm_.clear();
        toolLoading_=false;toolWait_=-2;
        if(tab==ToolFiles){filePath_.clear();fileRoot_.clear();}
        if(tab>=ToolFiles)requestToolScan();
        dirty_=true;
    }
    void toolBack(){
        if(transfer_.active()){transfer_.cancel();bootComplete("Transfer cancelled");toolMessage_=transfer_.message();dirty_=true;return;}
        if(toolTab_==ToolFiles&&!filePath_.empty()){
            if(filePath_==fileRoot_){filePath_.clear();fileRoot_.clear();}
            else filePath_=parentPath(filePath_);
            toolCursor_={};requestToolScan();return;
        }
        if(toolTab_==ToolChooseEmulator){if(toolLoading_)cancelScans(16u);openTool(ToolRetro);return;}
        if(toolTab_==ToolBackups&&toolLoading_)cancelScans(1u);
        if(toolTab_!=ToolHub){openTool(ToolHub);return;}
        tools_=false;toolLoading_=false;toolWait_=-2;toolMessage_.clear();message_.clear();dirty_=true;
    }
    std::string storeDestination(const FileNode& app,bool& bundle)const{
        bundle=false;
        auto parent=parentPath(app.path);
        if(isHomebrewBundle(app.path,StoreRoot)){
            bundle=true;return joinPath("sdmc:/3ds",leafName(parent));
        }
        return joinPath("sdmc:/3ds",app.name);
    }
    void refreshRetroSelection(){
        retroEmulator_.clear();
        if(toolTab_!=ToolRetro)return;
        auto* item=selectedTool();
        if(item)retroEmulator_=readRetroMapping(RetroConfig,retroPlatform(item->file.path));
    }
    bool writableFolder()const{
        if(filePath_.empty())return false;
        return pathWithin(WorkspaceFiles,filePath_)||pathWithin("sdmc:/ultraos/media",filePath_)||pathWithin(RetroRoot,filePath_);
    }
    void scanTool(){
        if(!tools_||toolTab_<ToolFiles)return;
        toolItems_.clear();toolLoading_=false;std::string error;
        if(toolTab_==ToolFiles){
            if(filePath_.empty()){
                ensureDirectory(WorkspaceFiles);ensureDirectory(StoreRoot);ensureDirectory(BackupRoot);ensureDirectory(RetroRoot);
                const std::array<std::pair<const char*,const char*>,8> roots={{{"Solis Files",WorkspaceFiles},{"Media","sdmc:/ultraos/media"},{"Retro ROMs",RetroRoot},{"Homebrew","sdmc:/3ds"},{"Save backups",BackupRoot},{"Offline store",StoreRoot},{"Emulator saves","sdmc:/saves"},{"Local artwork","sdmc:/solis/covers"}}};
                for(auto& root:roots){FileNode node;if(localInfo(root.second,node)&&node.directory)toolItems_.push_back({root.first,node.path,node,0});}
            }else{
                std::vector<FileNode> nodes;bool ok=listLocal(filePath_,nodes,error);
                if(!ok&&!error.empty())toolMessage_=error;
                for(auto& node:nodes){
                    std::string detail=node.directory?"Folder":formatSize(node.size);
                    if(node.name.size()>=14&&node.name.compare(node.name.size()-14,14,".solis-partial")==0)detail="Incomplete transfer";
                    toolItems_.push_back({node.name,detail,node,0});
                }
            }
        }else if(toolTab_==ToolBackups){
            if(!gamesLoaded_){toolLoading_=true;requestGames();dirty_=true;return;}
            for(const auto& e:games_.installed)if(titleVerified(e)&&e.mediaType==MEDIATYPE_SD&&(e.titleId>>32)==0x00040000)
                toolItems_.push_back({e.name,e.path,{e.name,e.path,true,0},e.titleId});
            if(toolItems_.empty())toolMessage_="No accessible SD-installed 3DS titles in catalog.";
        }else if(toolTab_==ToolRetro){
            ensureDirectory(RetroRoot);
            auto result=scanFiles(RetroRoot,{".gb",".gbc",".gba",".nes",".sfc",".smc",".md",".gen",".sms",".gg",".pce",".ws",".wsc",".nds"},2);
            for(auto& e:result.entries)toolItems_.push_back({e.name,retroPlatform(e.path)+" / "+formatSize(e.size),{leafName(e.path),e.path,false,e.size},0});
            if(result.capped)toolMessage_="First 256 ROMs shown. Organize folders on Mac.";
        }else if(toolTab_==ToolStore){
            ensureDirectory(StoreRoot);
            auto result=scanFiles(StoreRoot,{".3dsx"},1);
            for(auto& e:result.entries){
                FileNode node{leafName(e.path),e.path,false,e.size};bool bundle=false;auto dest=storeDestination(node,bundle);
                std::string detail=localExists(dest)?"Installed / exists":(bundle?"Package / ":"Executable / ")+formatSize(e.size);
                if(!validHomebrew(e.path))detail="Invalid 3DSX";
                toolItems_.push_back({homebrewDisplayName(e.path),detail,node,0});
            }
        }else if(toolTab_==ToolChooseEmulator){
            if(!appsLoaded_){toolLoading_=true;queueScans(16u);dirty_=true;return;}
            for(const auto& e:games_.homebrew)
                if(foldSearch(e.name).find("solis")==std::string::npos)
                    toolItems_.push_back({e.name,e.path,{leafName(e.path),e.path,false,e.size},0});
        }
        toolCursor_.clamp(static_cast<int>(toolItems_.size()),ToolRows);
        if(toolTab_==ToolRetro&&!retroRestorePath_.empty()){
            for(int i=0;i<static_cast<int>(toolItems_.size());i++)if(toolItems_[i].file.path==retroRestorePath_){toolCursor_.select(i,toolItems_.size(),ToolRows);break;}
            retroRestorePath_.clear();
        }
        refreshRetroSelection();dirty_=true;
    }
    void toolMove(int delta){
        if(toolTab_==ToolHub){hubSelection_=std::clamp(hubSelection_+delta,0,5);dirty_=true;return;}
        if(toolLoading_||transfer_.active())return;
        if(toolTab_>=ToolFiles){toolCursor_.move(delta,toolItems_.size(),ToolRows);toolConfirm_.clear();toolMessage_.clear();refreshRetroSelection();dirty_=true;}
    }
    bool confirmTool(const std::string& key,const std::string& description){
        if(toolConfirm_!=key){toolConfirm_=key;toolMessage_=description;dirty_=true;return false;}
        toolConfirm_.clear();return true;
    }
    bool beginTransfer(std::unique_ptr<CopySource> source,const FileNode& node,const std::string& destination,bool store=false){
        std::string error;
        if(!transfer_.start(std::move(source),node,destination,error)){toolMessage_=error;dirty_=true;return false;}
        if(audio_.active()&&!audio_.paused())audio_.togglePause();
        transferWasStore_=store;transferRefresh_=0;transferWait_=-1;bootPending("Verified SD transfer running");toolMessage_="Copying and verifying. B cancels.";dirty_=true;return true;
    }
    void clipboardCopy(){
        auto* item=selectedTool();if(!item||filePath_.empty()){toolMessage_="Select a file or folder first.";dirty_=true;return;}
        clipboard_=item->file;clipboardSet_=true;toolMessage_="Copied to clipboard. Open destination and Paste.";dirty_=true;
    }
    void clipboardPaste(){
        if(!clipboardSet_||!writableFolder()){toolMessage_="Paste into Solis Files, Media or ROMs.";dirty_=true;return;}
        FileNode fresh;
        if(!localInfo(clipboard_.path,fresh)||fresh.directory!=clipboard_.directory){toolMessage_="Source no longer available.";dirty_=true;return;}
        auto dest=joinPath(filePath_,fresh.name);
        if(dest.empty()||localExists(dest)){toolMessage_="Destination exists. Nothing overwritten.";dirty_=true;return;}
        if(fresh.directory&&pathWithin(fresh.path,dest)){toolMessage_="Cannot copy a folder inside itself.";dirty_=true;return;}
        beginTransfer(localCopySource(),fresh,dest);
    }
    std::string askName(const char* hint,const std::string& original=""){
        SwkbdState keyboard{};char text[97]{};
        swkbdInit(&keyboard,SWKBD_TYPE_NORMAL,2,96);swkbdSetHintText(&keyboard,hint);
        if(!original.empty())swkbdSetInitialText(&keyboard,original.c_str());
        return swkbdInputText(&keyboard,text,sizeof text)==SWKBD_BUTTON_CONFIRM?std::string(text):std::string{};
    }
    void toolNewFolder(){
        if(!writableFolder()){toolMessage_="Choose a writable user folder.";dirty_=true;return;}
        auto name=askName("New folder name");
        if(!name.empty()){std::string error;makeFolder(filePath_,name,error);toolMessage_=error;requestToolScan();}
    }
    void toolRename(){
        auto* item=selectedTool();if(!item||filePath_.empty()||!pathWithin(WorkspaceFiles,filePath_)){toolMessage_="Rename is available inside Solis Files.";dirty_=true;return;}
        auto old=item->file.path;auto name=askName("Rename file or folder",item->file.name);
        if(!name.empty()){std::string error;renameManaged(WorkspaceFiles,old,name,error);toolMessage_=error;requestToolScan();}
    }
    void startSaveBackup(){
        auto* item=selectedTool();if(!item||!item->title)return;
        if(!confirmTool("save:"+item->file.path,"Select Backup again to copy the save (read-only)."))return;
        if(!ensureDirectory(BackupRoot)){toolMessage_="Cannot create backups folder.";dirty_=true;return;}
        auto parent=joinPath(BackupRoot,item->file.path);
        if(!ensureDirectory(parent)){toolMessage_="Cannot create title backup folder.";dirty_=true;return;}
        char stamp[32]{};auto now=std::time(nullptr);auto* tm=std::localtime(&now);
        if(!tm||!std::strftime(stamp,sizeof stamp,"%Y%m%d-%H%M%S",tm))std::snprintf(stamp,sizeof stamp,"backup-%lu",static_cast<unsigned long>(svcGetSystemTick()));
        std::string dest;
        for(int i=0;i<100;i++){auto name=std::string(stamp)+(i?"-"+std::to_string(i):"");auto test=joinPath(parent,name);if(!localExists(test)&&!localExists(test+".solis-partial")){dest=test;break;}}
        if(dest.empty()){toolMessage_="No unique backup directory available.";dirty_=true;return;}
        std::string error;bootPending("Opening read-only user save archive");
        auto source=openUserSave(item->title,error);bootComplete("User save archive request returned");
        if(!source){toolMessage_=error;dirty_=true;return;}
        FileNode root{item->name,"/",true,0};beginTransfer(std::move(source),root,dest);
    }
    void startStoreInstall(){
        auto* item=selectedTool();if(!item)return;
        if(!validHomebrew(item->file.path)){toolMessage_="Invalid or unsupported 3DSX package.";dirty_=true;return;}
        bool bundle=false;auto dest=storeDestination(item->file,bundle);
        if(dest.empty()||localExists(dest)){toolMessage_="Already exists. No overwrite allowed.";dirty_=true;return;}
        if(!confirmTool("store:"+item->file.path,"Select Install again to copy to /3ds."))return;
        if(!ensureDirectory("sdmc:/3ds")){toolMessage_="Cannot create homebrew directory.";dirty_=true;return;}
        FileNode source=item->file;
        if(bundle&&!localInfo(parentPath(source.path),source)){toolMessage_="Package folder missing.";dirty_=true;return;}
        beginTransfer(localCopySource(),source,dest,true);
    }
    void chooseEmulator(){
        auto* item=selectedTool();if(!item)return;
        retroRom_=item->file.path;retroSystem_=retroPlatform(retroRom_);
        if(retroSystem_.empty())return;
        openTool(ToolChooseEmulator);
    }
    void launchRetro(){
        auto* item=selectedTool();if(!item)return;
        if(retroEmulator_.empty()){chooseEmulator();return;}
        if(!confirmTool("retro:"+item->file.path,"Select Play again to open the external emulator."))return;
        std::string error;bootPending("Requesting emulator handoff");
        bool ok=handoffHomebrew(retroEmulator_,item->file.path,error);bootComplete("Emulator handoff returned");
        if(ok)running_=false;else{toolMessage_=error;dirty_=true;}
    }
    void selectEmulator(){
        auto* item=selectedTool();if(!item)return;
        if(!writeRetroMapping(RetroConfig,retroSystem_,item->file.path)){toolMessage_="Could not save emulator association.";dirty_=true;return;}
        // Preserve the selected ROM if possible on the next scan.
        openTool(ToolRetro);retroRestorePath_=retroRom_;toolMessage_="Emulator linked. Select Play.";
    }
    void toolActivate(){
        if(toolTab_==ToolHub){
            constexpr int tabs[]={ToolFiles,ToolBackups,ToolRetro,ToolStore,ToolTimer,ToolDiagnostics};
            openTool(tabs[hubSelection_]);return;
        }
        auto* item=selectedTool();if(!item)return;
        if(toolTab_==ToolFiles){
            if(item->file.directory){if(filePath_.empty())fileRoot_=item->file.path;filePath_=item->file.path;toolCursor_={};requestToolScan();}
            else if(pathWithin("sdmc:/3ds",item->file.path)&&extension(item->file.path)==".3dsx"){
                if(!confirmTool("app:"+item->file.path,"A again to launch the local app."))return;
                std::string error;bootPending("File manager homebrew handoff");
                bool ok=handoffHomebrew(item->file.path,"",error);bootComplete("Homebrew handoff returned");
                if(ok){recordRecent(recent_,"H:"+item->file.path);saveKeys(RecentFile,recent_);running_=false;}
                else{toolMessage_=error;dirty_=true;}
            }else{toolMessage_="X: Copy file. R: Rename in Solis Files.";dirty_=true;}
        }else if(toolTab_==ToolBackups)startSaveBackup();
        else if(toolTab_==ToolRetro)launchRetro();
        else if(toolTab_==ToolStore)startStoreInstall();
        else if(toolTab_==ToolChooseEmulator)selectEmulator();
    }
    void topTools(){
        label(13,44,toolTitle(),0.76f,p_.ink,374);
        if(transfer_.active()){
            box(12,82,376,125,p_.panel);
            label(25,92,"Verifying file transfer",0.58f,p_.ink,345);
            label(25,120,transfer_.currentName(),0.52f,p_.muted,345);
            label(25,147,formatSize(transfer_.bytes())+" copied / "+formatSize(transfer_.verifiedBytes())+" verified",0.48f,p_.accent,345);
            label(25,174,std::to_string(transfer_.files())+" completed files",0.46f,p_.muted,345);
            label(13,221,"B: Cancel. Originals are unchanged.",0.43f,p_.muted,374);return;
        }
        box(12,82,376,125,p_.panel);
        if(toolTab_==ToolTimer){
            label(25,92,timerTool_.preset()?"Countdown":"Stopwatch",0.48f,p_.muted);
            centered(20,108,360,61,durationLabel(timerTool_.displayedSeconds()),1.12f,p_.ink);
            centered(20,169,360,23,timerTool_.finished()?"Time is up":timerTool_.running()?"Running":"Paused / ready",0.50f,timerTool_.finished()?p_.good:p_.accent);
        }else if(toolTab_==ToolDiagnostics){
            label(25,92,std::string(consoleModelName(consoleModel_))+(safeMode_?" / Safe":" / Normal"),0.54f,p_.ink,345);
            label(25,121,std::string("Battery: ")+(batteryExact_?"measured by MCU":standardLevel_>=0?"standard estimate":"unavailable"),0.47f,p_.muted,345);
            label(25,144,std::string("Titles: ")+std::to_string(verifiedTitles_.size())+" verified / "+std::to_string(games_.installed.size())+" listed",0.47f,p_.muted,345);
            label(25,167,installedWorker_.busy()?"Title worker: "+installedProgress_:storageKnown_?formatSize(freeStorage_)+" free":"SD capacity: not checked",0.47f,p_.muted,345);
            label(25,189,envIsHomebrew()?(homebrewLaunchContext()?"Homebrew mode: 3DSX launch supported":"Homebrew mode: use HBL for 3DSX"):"Installed mode: native titles / HBL for 3DSX",0.39f,p_.muted,345);
        }else if(toolTab_==ToolHub){
            constexpr const char* title[]={"File manager","Save backups","Retro library","Offline store","Clock & timer","Diagnostics"};
            constexpr const char* subtitle[]={"Browse, copy, create folders and rename managed files.","Read-only exports of SD-installed 3DS saves.","Organize ROMs and launch your own emulator.","Install homebrew packages from your SD card.","Stopwatch and countdown.","Battery access, storage and boot status."};
            label(25,98,title[hubSelection_],0.72f,p_.ink,345);
            label(25,143,subtitle[hubSelection_],0.48f,p_.muted,342);
            label(25,174,"A  Open selected tool",0.46f,p_.accent,345);
        }else if(toolLoading_){
            label(25,115,"Reading SD catalog...",0.67f,p_.ink,345);
            label(25,160,"The launcher is not loading these tools at boot.",0.44f,p_.muted,345);
        }else if(toolTab_==ToolFiles){
            auto* item=selectedTool();
            label(25,92,filePath_.empty()?"SD locations":uiText(filePath_,80),0.45f,p_.muted,345);
            label(25,119,item?item->name:"Empty folder",0.66f,p_.ink,345);
            label(25,148,item?item->detail:"Create folders or paste a file here.",0.48f,p_.muted,345);
            label(25,175,clipboardSet_?"Clipboard: "+clipboard_.name:"Clipboard empty",0.43f,p_.accent,345);
        }else if(toolTab_==ToolBackups){
            auto* item=selectedTool();label(25,92,item?item->name:"No SD titles",0.66f,p_.ink,345);
            label(25,125,item?item->file.path:"Scan Games first.",0.47f,p_.muted,345);
            label(25,153,"Read-only save export. No restore or delete.",0.47f,p_.accent,345);
            label(25,180,"Destination: SD:/solis/backups/",0.42f,p_.muted,345);
        }else if(toolTab_==ToolRetro){
            auto* item=selectedTool();label(25,92,item?item->name:"Add your own ROM files",0.66f,p_.ink,345);
            label(25,124,item?item->detail:"SD:/roms/ (up to two subfolders deep)",0.47f,p_.muted,345);
            label(25,152,retroEmulator_.empty()?"Emulator: not linked":"Emulator: "+leafName(retroEmulator_),0.47f,p_.accent,345);
            label(25,180,"External emulator receives ROM path if supported.",0.40f,p_.muted,345);
        }else if(toolTab_==ToolStore){
            auto* item=selectedTool();label(25,92,item?item->name:"No packages",0.64f,p_.ink,345);
            label(25,124,item?item->detail:"Put .3dsx files or named app folders in SD:/solis/store/",0.47f,p_.muted,345);
            label(25,153,"Local packages only. No downloads or CIA installs.",0.46f,p_.accent,345);
            label(25,180,"Verified copy to /3ds; existing files untouched.",0.40f,p_.muted,345);
        }else{
            auto* item=selectedTool();label(25,92,"Link "+retroSystem_,0.65f,p_.ink,345);
            label(25,124,item?item->name:"Install an emulator locally first.",0.49f,p_.muted,345);
            label(25,150,"Choose an emulator that supports this system.",0.46f,p_.accent,345);
            label(25,180,"Association saved on SD; ROM is not modified.",0.40f,p_.muted,345);
        }
        label(13,221,toolMessage_.empty()?(toolTab_==ToolHub?"B: Home":"B: Back"):toolMessage_,0.43f,p_.muted,374);
    }
    void bottomTools(){
        if(transfer_.active()){
            centered(8,28,304,52,"Transfer in progress",0.72f,p_.ink);
            centered(8,85,304,35,"CRC checked after each file",0.49f,p_.muted);
            button(8,165,304,55,"B  Cancel transfer",0.61f,p_.raised,p_.ink);return;
        }
        if(toolTab_==ToolHub){
            label(11,7,"Tools",0.64f,p_.ink);
            constexpr const char* names[]={"Files","Save backups","Retro","Offline store","Timer","Diagnostics"};
            constexpr const char* sub[]={"SD file manager","Read-only exports","ROM library","Local homebrew","Clock tools","Device status"};
            for(int i=0;i<6;i++){
                float x=8+(i%2)*156,y=30+(i/2)*58;bool sel=i==hubSelection_;
                box(x,y,148,52,sel?p_.accent:p_.panel);
                centered(x,y+5,148,25,names[i],0.60f,sel?p_.accentInk:p_.ink,2.f);
                centered(x,y+29,148,18,sub[i],0.39f,sel?p_.accentInk:p_.muted,2.f);
            }
            button(8,208,304,26,"B  Back",0.49f,p_.raised,p_.ink);return;
        }
        if(toolTab_==ToolTimer){
            button(8,8,304,27,"Timer",0.56f,p_.panel,p_.ink);
            box(8,47,304,49,p_.panel);
            centered(8,47,304,30,timerTool_.preset()?"Countdown "+std::to_string(timerTool_.preset()/60)+" min":"Stopwatch",0.60f,p_.ink);
            centered(8,77,304,18,"Tap to cycle mode",0.42f,p_.muted);
            button(8,108,148,64,timerTool_.running()?"Pause":"Start",0.66f,p_.accent,p_.accentInk);
            button(164,108,148,64,"Reset",0.66f,p_.panel,p_.ink);
            centered(8,180,304,24,"A: Start/Pause   X: Reset   Y: Mode",0.42f,p_.muted);
            button(8,207,304,27,"B  Back",0.52f,p_.raised,p_.ink);return;
        }
        if(toolTab_==ToolDiagnostics){
            centered(8,8,304,27,"Diagnostics",0.56f,p_.ink);
            box(8,47,304,48,p_.panel);
            centered(8,47,304,29,"Read exact battery",0.57f,p_.ink);
            centered(8,76,304,17,batteryExact_?"Measured automatically; tap to refresh":"Automatic / estimate until measured",0.42f,p_.muted,1.f);
            box(8,101,304,48,p_.panel);
            centered(8,101,304,29,"Check SD storage",0.57f,p_.ink);
            centered(8,130,304,17,"Manual diagnostic request",0.42f,p_.muted,1.f);
            centered(8,165,304,26,"Hold L on launch for recovery",0.43f,p_.muted);
            button(8,207,304,27,"B  Back",0.52f,p_.raised,p_.ink);return;
        }
        centered(8,3,304,26,toolTab_==ToolChooseEmulator?retroSystem_:toolTitle(),0.58f,p_.ink);
        if(toolLoading_)centered(8,55,304,55,"Loading...",0.6f,p_.muted);
        else if(toolItems_.empty())centered(8,55,304,55,"No entries",0.6f,p_.muted);
        for(int r=0;r<ToolRows&&!toolLoading_&&toolCursor_.first+r<static_cast<int>(toolItems_.size());r++){
            int i=toolCursor_.first+r;const auto& item=toolItems_[i];bool sel=i==toolCursor_.selected;float y=34+r*34;
            box(8,y,304,31,sel?p_.raised:p_.panel);
            if(sel)rect(8,y+3,3,25,p_.accent);
            label(18,y+1,item.name,0.50f,p_.ink,282);
            label(18,y+16,item.detail,0.36f,p_.muted,282);
        }
        if(toolItems_.size()>ToolRows){
            float h=std::max(7.f,132.f*ToolRows/toolItems_.size());
            rect(315,34,2,132,p_.border);rect(315,34+(132-h)*toolCursor_.first/std::max(1,static_cast<int>(toolItems_.size())-ToolRows),2,h,p_.accent);
        }
        if(toolTab_==ToolFiles){
            button(8,174,73,28,"Back",0.48f,p_.panel,p_.ink);
            button(85,174,73,28,"Copy",0.48f,p_.panel,p_.ink);
            button(162,174,73,28,"Paste",0.48f,clipboardSet_&&writableFolder()?p_.accent:p_.panel,clipboardSet_&&writableFolder()?p_.accentInk:p_.ink);
            button(239,174,73,28,"Folder",0.48f,p_.panel,p_.ink);
            button(8,207,148,27,"Rename (R)",0.46f,p_.raised,p_.ink);
            button(164,207,148,27,"Refresh (L)",0.46f,p_.raised,p_.ink);
        }else{
            button(8,174,73,28,"Back",0.48f,p_.panel,p_.ink);
            auto action=toolConfirm_.empty()?(toolTab_==ToolBackups?"Backup":toolTab_==ToolRetro?"Play":toolTab_==ToolStore?"Install":"Link"):"Confirm";
            button(85,174,149,28,action,0.52f,p_.accent,p_.accentInk);
            button(238,174,74,28,"Refresh",0.43f,p_.panel,p_.ink);
            if(toolTab_==ToolBackups)button(8,207,304,27,"Backup history (Y)",0.47f,p_.raised,p_.ink);
            else if(toolTab_==ToolRetro)button(8,207,304,27,"Choose emulator (Y)",0.47f,p_.raised,p_.ink);
            else button(8,207,304,27,"B  Back to tools",0.47f,p_.raised,p_.ink);
        }
    }
    void backupHistory(){openTool(ToolFiles);filePath_=BackupRoot;fileRoot_=BackupRoot;ensureDirectory(BackupRoot);requestToolScan();}
    void inputTools(u32 down,u32 repeat){
        if(transfer_.active()){
            if(down&KEY_B)toolBack();
            else if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);if(t.py>=165&&t.py<220)toolBack();}
            return;
        }
        if(down&KEY_B){toolBack();return;}
        if(toolTab_==ToolHub){
            if((down|repeat)&(KEY_DLEFT|KEY_CPAD_LEFT))toolMove(-1);
            if((down|repeat)&(KEY_DRIGHT|KEY_CPAD_RIGHT))toolMove(1);
            if((down|repeat)&(KEY_DUP|KEY_CPAD_UP))toolMove(-2);
            if((down|repeat)&(KEY_DDOWN|KEY_CPAD_DOWN))toolMove(2);
            if(down&KEY_A){toolActivate();return;}
            if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);
                if(t.py>=208){toolBack();return;}
                if(t.px>=8&&t.px<312&&t.py>=30&&t.py<198&&(t.px-8)%156<148&&(t.py-30)%58<52){hubSelection_=2*((t.py-30)/58)+(t.px-8)/156;toolActivate();}
            }return;
        }
        if(toolTab_==ToolTimer||toolTab_==ToolDiagnostics){
            if(toolTab_==ToolTimer){if(down&KEY_A)timerTool_.toggle();if(down&KEY_X)timerTool_.reset();if(down&KEY_Y)cycleTimer();}
            else {if(down&KEY_A){refreshBattery();toolMessage_=message_;}if(down&KEY_X){refreshStorage();toolMessage_=storageKnown_?"SD capacity refreshed.":"SD capacity unavailable.";}}
            if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);
                if(t.py>=207){toolBack();return;}
                if(toolTab_==ToolTimer){if(t.py>=47&&t.py<96)cycleTimer();else if(t.py>=108&&t.py<172){if(t.px<160)timerTool_.toggle();else timerTool_.reset();}}
                else if(t.py>=47&&t.py<95){refreshBattery();toolMessage_=message_;}else if(t.py>=101&&t.py<149){refreshStorage();toolMessage_=storageKnown_?"SD capacity refreshed.":"SD capacity unavailable.";}
            }if(down)dirty_=true;return;
        }
        if(toolLoading_)return;
        if((down|repeat)&(KEY_DUP|KEY_CPAD_UP))toolMove(-1);
        if((down|repeat)&(KEY_DDOWN|KEY_CPAD_DOWN))toolMove(1);
        if((down|repeat)&(KEY_DLEFT|KEY_CPAD_LEFT))toolMove(-ToolRows);
        if((down|repeat)&(KEY_DRIGHT|KEY_CPAD_RIGHT))toolMove(ToolRows);
        if(down&KEY_A){toolActivate();return;}
        if(toolTab_==ToolFiles){
            if(down&KEY_X)clipboardCopy();
            else if(down&KEY_Y)clipboardPaste();
            else if(down&KEY_SELECT)toolNewFolder();
            else if(down&KEY_R)toolRename();
            else if(down&KEY_L)requestToolScan();
        }else{
            if(down&KEY_X){if(toolTab_==ToolBackups)gamesLoaded_=false;else if(toolTab_==ToolChooseEmulator)appsLoaded_=false;requestToolScan();}
            if(down&KEY_Y){if(toolTab_==ToolBackups)backupHistory();else if(toolTab_==ToolRetro)chooseEmulator();}
        }
        if(down&KEY_TOUCH){
            touchPosition t;hidTouchRead(&t);
            if(t.px<8||t.px>=312)return;
            if(t.py>=34&&t.py<170&&(t.py-34)%34<31){
                int i=toolCursor_.first+(t.py-34)/34;
                if(i<static_cast<int>(toolItems_.size())){
                    if(i==toolCursor_.selected)toolActivate();
                    else{toolCursor_.select(i,toolItems_.size(),ToolRows);toolConfirm_.clear();toolMessage_.clear();refreshRetroSelection();dirty_=true;}
                }return;
            }
            if(t.py>=174&&t.py<202){
                if(t.px<81){toolBack();return;}
                if(toolTab_==ToolFiles){if(t.px<159)clipboardCopy();else if(t.px<237)clipboardPaste();else toolNewFolder();}
                else if(t.px<238)toolActivate();
                else {if(toolTab_==ToolBackups)gamesLoaded_=false;else if(toolTab_==ToolChooseEmulator)appsLoaded_=false;requestToolScan();}
            }else if(t.py>=207&&t.py<234){
                if(toolTab_==ToolFiles){if(t.px<160)toolRename();else requestToolScan();}
                else if(toolTab_==ToolBackups)backupHistory();
                else if(toolTab_==ToolRetro)chooseEmulator();
                else toolBack();
            }
        }
    }
