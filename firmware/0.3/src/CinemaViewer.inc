// Included by fInfoViewer.cpp: modal main-loop video extension for CE Original.
// Two RGB332 surfaces use the existing InfoViewer image region, never sample SDRAM.
bool cInfoViewer::isCinemaFile(const char* name)
{
#ifdef PLATFORM_IMX
    (void)name;
    return false;
#else
    return name && FileBrowser::checkFilenameExtension(name, "tcv");
#endif
}

void cInfoViewer::closeCinemaFile()
{
    cinemaEndSample(false);
    cinemaStopAudio();
    if (cinemaFile != nullptr)
    {
        auto* fs=platform->getFileSystem();
        fs->closeFile(cinemaFile);
        cinemaFile=nullptr;
    }
    cinemaPlaying=cinemaLoading=cinemaPending=false;
}

void cInfoViewer::cinemaError(const char* reason)
{
    closeCinemaFile();
    display.setControlHide(image);
    display.refreshControl(image);
    polystrncpy(cinemaStatus,reason,sizeof(cinemaStatus));
    titleBar->showRightLabel(true);
    titleBar->setRightLabel(cinemaStatus);
    display.setControlText(label[1],"");
    display.refreshControl(label[1]);
}

void cInfoViewer::startCinema()
{
    closeCinemaFile();
    cinemaBrowsing=false;
    cinemaShown=cinemaNext=cinemaLoaded=0;
    cinemaFront=0;
    cinemaValid=false;
    cinemaHasAudio=false;
    cinemaAudioNotice=false;
    cinemaWaveBytes=0;
    snprintf(titleText,sizeof(titleText),"Cinema: %.48s",initialFileName);
    titleBar->setTitle(titleText);
    display.setControlHide(infoTextBox);
    display.refreshControl(infoTextBox);
    display.setControlHide(image);
    display.setControlPosition(image,80,44);
    display.setControlStyle(image,controlStyleCinema);
    display.setControlData(image,nullptr);

    const char* labels[8]={"Restart","Pause","Stop","-5 sec","+5 sec","","","Movies"};
    for (uint8_t i=0;i<8;i++)
    {
        display.setControlColors(label[i],display.getTheme().activeButtonLabelsColors);
        display.setControlText(label[i],labels[i]);
        display.refreshControl(label[i]);
    }
    // A musical performance or recording always takes precedence over Cinema.
    if (sequencer.getSeqState()!=Sequencer::SEQ_STATE_STOP || sequencer.isRec())
    {
        cinemaError("Stop music / REC first");
        return;
    }
    auto* fs=platform->getFileSystem();
    char path[kMaxFilePathLen+1]{};
    if (!fs || !fs->isSdCardInserted() ||
        !FileOpsWorker::joinPath(currentDir,initialFileName,path,sizeof(path)))
    {
        cinemaError("SD/path unavailable");
        return;
    }
    auto [ok,handle]=fs->openFile(path,FileSystem::FileOpenMode::kRead);
    if (!ok || handle==nullptr)
    {
        cinemaError("Cannot open TCV");
        return;
    }
    cinemaFile=handle;
    uint8_t h[cinema_ce::header]{};
    cinema_ce::Clip clip;
    if (fs->readFile(h,sizeof(h),cinemaFile)!=int32_t(sizeof(h)) ||
        !cinema_ce::parse(h,fs->getFileSize(cinemaFile),clip))
    {
        cinemaError("Invalid TCV video");
        return;
    }
    // CE grants the image viewer 640 KB in RAM_G. We use only 115,200 bytes.
    if (InfoViewerJpegAddress < 300000 ||
        InfoViewerJpegAddress+2*cinema_ce::bytes > 1048576u)
    {
        cinemaError("Display RAM unavailable");
        return;
    }
    cinemaFrames=clip.frames;
    cinemaFps=clip.fps;
    cinemaFindAudio(path);
    cinemaPlaying=cinemaPending=true;
    cinemaDue=platform->getTimer()->millis();
    cinemaLabels();
}

void cInfoViewer::cinemaLabels()
{
    if (!cinemaFile) return;
    snprintf(cinemaStatus,sizeof(cinemaStatus),"%lu/%lu s %s",
             static_cast<unsigned long>(cinemaShown/cinemaFps),
             static_cast<unsigned long>(cinemaFrames/cinemaFps),
             cinemaAudioNotice?"AUDIO ERR":cinemaAudioOwned?"AUDIO ON":cinemaHasAudio?"WAV OK":"NO WAV");
    titleBar->showRightLabel(true);
    titleBar->setRightLabel(cinemaStatus);
    display.setControlText(label[1],cinemaPlaying?"Pause":"Play");
    display.refreshControl(label[1]);
    display.setControlText(label[5],cinemaHasAudio?"Sample":"");
    display.refreshControl(label[5]);
}

void cInfoViewer::cinemaToggle()
{
    if (cinemaBrowsing) { cinemaOpenSelected(); return; }
    if (!cinemaFile) return;
    if(cinemaSampleOut) return;
    if(cinemaPlaying){
        cinemaPlaying=false;
        cinemaStopAudio();
        cinemaLoading=false;
        cinemaPending=false;
    } else {
        cinemaPlaying=true;
        cinemaAudioNotice=false;
        if(cinemaValid && cinemaShown+1==cinemaFrames) cinemaShown=0;
        cinemaNext=cinemaValid?cinemaShown:0;
        cinemaLoading=false;
        cinemaPending=true;
    }
    cinemaLabels();
}

void cInfoViewer::cinemaSeek(int seconds)
{
    if (cinemaBrowsing) { cinemaMove(seconds>0?1:seconds<0?-1:0); return; }
    if (!cinemaFile || cinemaSampleOut) return;
    cinemaStopAudio();
    cinemaAudioNotice=false;
    int64_t frame=int64_t(cinemaValid?cinemaShown:0)+int64_t(seconds)*cinemaFps;
    if (frame<0) frame=0;
    if (frame>=cinemaFrames) frame=cinemaFrames-1;
    cinemaNext=static_cast<uint32_t>(frame);
    cinemaPending=true;
    cinemaLoading=false;
    cinemaLabels();
}

void cInfoViewer::cinemaButton(uint8_t button)
{
    if (cinemaBrowsing) {
        if(button==interfaceButton0){currentDir[0]=0; cinemaBrowse(false);}
        else if(button==interfaceButton1 || button==interfaceButtonPlay) cinemaOpenSelected();
        else if(button==interfaceButton2) cinemaParent();
        else if(button==interfaceButton3) cinemaMove(-1);
        else if(button==interfaceButton4) cinemaMove(1);
        else if(button==interfaceButton6) cinemaBrowse(true);
        else if(button==interfaceButton7) closeViewer();
        return;
    }
    if (button==interfaceButton7) { cinemaBrowse(false); return; }
    if (!cinemaFile || cinemaSampleOut) return;
    if (button==interfaceButton5) { cinemaStartSample(); return; }
    if (button==interfaceButton0) {
        cinemaStopAudio();
        cinemaNext=0;
        cinemaPlaying=cinemaPending=true;
        cinemaLoading=false;
        cinemaAudioNotice=false;
        cinemaLabels();
    }
    else if (button==interfaceButton1 || button==interfaceButtonPlay) cinemaToggle();
    else if (button==interfaceButton2)
    {
        cinemaPlaying=false;
        cinemaStopAudio();
        cinemaNext=0;
        cinemaLoading=false;
        cinemaPending=true;
        cinemaLabels();
    }
    else if (button==interfaceButton3) cinemaSeek(-5);
    else if (button==interfaceButton4) cinemaSeek(5);
}

void cInfoViewer::updateCinema()
{
    if (!cinemaFile) return;
    auto* fs=platform->getFileSystem();
    if (!fs->isSdCardInserted() || !fs->isFileOpen(cinemaFile))
    {
        cinemaError("SD disconnected");
        return;
    }
    if (sequencer.getSeqState()!=Sequencer::SEQ_STATE_STOP || sequencer.isRec())
    {
        cinemaError("Music/REC: video closed");
        return;
    }
    auto* drv=display.getDisplayDriver();
    if (!drv) { cinemaError("Display unavailable"); return; }
    if(cinemaSampleOut){cinemaUpdateSample();return;}
    auto now=platform->getTimer()->millis();
    if (!cinemaLoading)
    {
        if (!display.isControlsRefreshProcessIdle() || !drv->isDisplayListWriteDone() ||
            drv->isDisplayListSwapPending() || !drv->isCoProEmpty() ||
            display.getImgLoadState()==1 || display.getImgLoadState()==2) return;
        // Only start audio when the selected first/seek frame is already on screen.
        if(cinemaAudioPending && cinemaPlaying){
            cinemaAudioPending=false;
            cinemaStartAudio(cinemaShown);
        }
        if(!cinemaPending){
            if(!cinemaPlaying) return;
            // Video remains independently operable if native WAV stream fails.
            if(cinemaAudioOwned){
                auto* player=engine.getSdPlayer();
                uint32_t position=player->cinemaPlaybackBytes();
                if(!player->cinemaPlaybackActive() ||
                   (uint32_t(now-cinemaAudioStartTick)>600 && position==cinemaAudioStartBytes)){
                    cinemaAudioNotice=position+cinema_ce::bytesPerSecond/10<cinemaWaveBytes;
                    cinemaStopAudio();
                    cinemaAudioAttempted=true;
                    cinemaLabels();
                }
            }
            if(int32_t(now-cinemaDue)<0) return;
            if(cinemaValid && cinemaShown+1>=cinemaFrames){
                cinemaStopAudio();
                cinemaPlaying=false;
                cinemaLabels();
                return;
            }
        }
        if (!fs->seekFile(cinema_ce::offset(cinemaNext),cinemaFile))
        {
            cinemaError("SD seek failed"); return;
        }
        cinemaTarget=cinemaNext;
        cinemaLoaded=0;
        cinemaLoading=true;
        cinemaPending=false;
        cinemaDue=now+1000u/cinemaFps;
    }
    // The modal viewer already owns this scratch range. No permanent frame arrays.
    constexpr uint32_t chunk=4096;
    auto* data=tailBase();
    const uint32_t n=std::min(chunk,cinema_ce::bytes-cinemaLoaded);
    if (fs->readFile(data,n,cinemaFile)!=int32_t(n))
    {
        cinemaError("SD video read error"); return;
    }
    const uint32_t back=InfoViewerJpegAddress+uint32_t(cinemaFront^1)*cinema_ce::bytes;
    drv->writeDataRAMG(data,n,back+cinemaLoaded);
    cinemaLoaded+=n;
    if (cinemaLoaded!=cinema_ce::bytes) return;
    const bool newSecond=!cinemaValid || cinemaShown/cinemaFps!=cinemaTarget/cinemaFps;
    cinemaFront^=1;
    cinemaShown=cinemaTarget;
    cinemaValid=true;
    cinemaLoading=false;
    if(cinemaPlaying && cinemaHasAudio && !cinemaAudioOwned && !cinemaAudioNotice && !cinemaAudioAttempted)
        cinemaAudioPending=true;
    if (cinemaShown+1>=cinemaFrames) {

        cinemaNext=cinemaShown;
    } else cinemaNext=cinemaShown+1;
    display.setControlValue(image,InfoViewerJpegAddress+uint32_t(cinemaFront)*cinema_ce::bytes);
    display.setControlShow(image);
    display.refreshControl(image);
    if(cinemaAudioPending && cinemaPlaying){
        cinemaAudioPending=false;
        cinemaStartAudio(cinemaShown);
    }
    if(newSecond || cinemaShown+1>=cinemaFrames) cinemaLabels();
}

void cInfoViewer::cinemaStopAudio()
{
    cinemaAudioPending=false;
    cinemaAudioAttempted=false;
    if(cinemaAudioOwned){
        engine.getSdPlayer()->stop();
        cinemaAudioOwned=false;
    }
}
void cInfoViewer::cinemaFindAudio(const char* videoPath)
{
    size_t n=strlen(videoPath);
    if(n<4 || n>=sizeof(cinemaWavePath)) return;
    memcpy(cinemaWavePath,videoPath,n+1);
    memcpy(cinemaWavePath+n-4,".wav",5);
    auto* fs=platform->getFileSystem();
    if(!fs->exists(cinemaWavePath)) return;
    auto [ok,h]=fs->openFile(cinemaWavePath,FileSystem::FileOpenMode::kRead);
    if(!ok || !h){cinemaAudioNotice=true; return;}
    uint8_t hdr[cinema_ce::wavHeader]{};
    cinemaWaveBytes=cinema_ce::audioLength(cinemaFrames,cinemaFps);
    cinemaHasAudio=fs->readFile(hdr,sizeof(hdr),h)==int32_t(sizeof(hdr)) &&
      cinema_ce::wavValid(hdr,fs->getFileSize(h),cinemaWaveBytes);
    fs->closeFile(h);
    cinemaAudioNotice=!cinemaHasAudio;
}
void cInfoViewer::cinemaStartAudio(uint32_t frame)
{
    if(!cinemaHasAudio || !cinemaPlaying) return;
    cinemaAudioAttempted=true;
    cinemaAudioNotice=false;
    if(engine.getSdPlayer()->play(cinemaWavePath,cinema_ce::seekFraction(frame,cinemaFrames),65535)){
        cinemaAudioOwned=true;
        cinemaAudioStartTick=platform->getTimer()->millis();
        cinemaAudioStartBytes=engine.getSdPlayer()->cinemaPlaybackBytes();
    } else {
        cinemaAudioNotice=true;
        cinemaDue=platform->getTimer()->millis();
    }
    cinemaLabels();
}
void cInfoViewer::cinemaEndSample(bool success)
{
    if(!cinemaSampleIn && !cinemaSampleOut) return;
    auto* fs=platform->getFileSystem();
    if(cinemaSampleIn) fs->closeFile(cinemaSampleIn);
    if(cinemaSampleOut){
        fs->closeFile(cinemaSampleOut);
        if(!success) fs->remove(cinemaSamplePath);
    }
    cinemaSampleIn=cinemaSampleOut=nullptr;
    cinemaSampleLeft=0;
}
void cInfoViewer::cinemaStartSample()
{
    if(!cinemaHasAudio || !cinemaValid || cinemaSampleOut) return;
    cinemaPlaying=cinemaPending=cinemaLoading=false;
    cinemaStopAudio();
    cinemaLabels();
    auto* fs=platform->getFileSystem();
    if(!fs->exists("/Samples")) fs->mkdir(0,"/Samples",true);
    if(!fs->exists("/Samples/Cinema")) fs->mkdir(0,"/Samples/Cinema",true);
    uint32_t offset=cinema_ce::audioLength(cinemaShown,cinemaFps);
    if(offset>=cinemaWaveBytes) return;
    cinemaSampleLeft=std::min(cinema_ce::bytesPerSecond*5,cinemaWaveBytes-offset);
    auto [ok,in]=fs->openFile(cinemaWavePath,FileSystem::FileOpenMode::kRead);
    if(!ok || !in) return;
    cinemaSampleIn=in;
    uint8_t h[cinema_ce::wavHeader]{};
    if(fs->readFile(h,sizeof(h),in)!=int32_t(sizeof(h)) ||
       !cinema_ce::wavValid(h,fs->getFileSize(in),cinemaWaveBytes) ||
       !fs->seekFile(cinema_ce::wavHeader+offset,in)){
        cinemaEndSample(false); return;
    }
    for(unsigned i=0;i<100;i++){
        snprintf(cinemaSamplePath,sizeof(cinemaSamplePath),"/Samples/Cinema/CIN_%05lu_%02u.wav",
                 static_cast<unsigned long>(cinemaShown),i);
        if(fs->exists(cinemaSamplePath)) continue;
        auto [opened,out]=fs->openFile(cinemaSamplePath,FileSystem::FileOpenMode::kWriteCreateNew);
        if(!opened || !out){cinemaEndSample(false); return;}
        cinemaSampleOut=out; break;
    }
    if(!cinemaSampleOut){cinemaEndSample(false);return;}
    cinema_ce::makeWav(h,cinemaSampleLeft);
    if(fs->writeFile(h,sizeof(h),cinemaSampleOut)!=int32_t(sizeof(h))){
        cinemaEndSample(false);return;
    }
    polystrncpy(cinemaStatus,"Saving sample...",sizeof(cinemaStatus));
    titleBar->setRightLabel(cinemaStatus);
}
void cInfoViewer::cinemaUpdateSample()
{
    auto* fs=platform->getFileSystem();
    auto* data=tailBase();
    uint32_t n=std::min(uint32_t(4096),cinemaSampleLeft);
    if(!n || fs->readFile(data,n,cinemaSampleIn)!=int32_t(n) ||
       fs->writeFile(data,n,cinemaSampleOut)!=int32_t(n)){
        cinemaEndSample(false);
        polystrncpy(cinemaStatus,"Sample failed",sizeof(cinemaStatus));
    } else {
        cinemaSampleLeft-=n;
        if(cinemaSampleLeft) return;
        cinemaEndSample(true);
        polystrncpy(cinemaStatus,"Sample saved",sizeof(cinemaStatus));
    }
    titleBar->setRightLabel(cinemaStatus);
}

void cInfoViewer::openCinemaBrowser(ModuleBase* caller)
{
#ifndef PLATFORM_IMX
    cinemaBrowserEntry=true;
    initialFileName[0]=0;
    auto* fs=platform->getFileSystem();
    polystrncpy(currentDir,fs && fs->isSdCardInserted() && fs->exists("/Cinema")?"Cinema":"",sizeof(currentDir));
    returnModule=caller;
    if(caller && caller!=this) mtInterface.deactivateModule(caller);
    mtInterface.activateModule(this,0);
#else
    (void)caller;
#endif
}

void cInfoViewer::cinemaBrowse(bool preserveSelection)
{
    closeCinemaFile();
    cinemaBrowsing=true;
    cinemaMode=true;
    int previous=preserveSelection?currentFileIndex:0;
    auto* base=externalRamScratchBuff+kViewerScratchBase;
    char* names=reinterpret_cast<char*>(base);
    siblingFiles=reinterpret_cast<char**>(base+kNamesBytes);
    constexpr int half=kMaxFilesListLength/2;
    cinemaFolderCount=0;
    filesCount=0;
    auto* fs=platform->getFileSystem();
    if(fs && fs->isSdCardInserted()){
        const char* dir=currentDir[0]?currentDir:"/";
        cinemaFolderCount=half;
        fs->listDirContents(dir,FileSystem::DirContentType::kFolders,nullptr,
                            names,kNamesBytes/2,kMaxFileNameLen,cinemaFolderCount,siblingFiles);
        int movies=kMaxFilesListLength-cinemaFolderCount;
        fs->listDirContents(dir,FileSystem::DirContentType::kFiles,
                            [](const char* n){return cInfoViewer::isCinemaFile(n);},
                            names+kNamesBytes/2,kNamesBytes-kNamesBytes/2,kMaxFileNameLen,
                            movies,siblingFiles+cinemaFolderCount);
        filesCount=cinemaFolderCount+movies;
    }
    currentFileIndex=filesCount?clamp(previous,0,filesCount-1):0;
    if(initialFileName[0]){
        for(int i=cinemaFolderCount;i<filesCount;i++)
            if(!strcasecmp(siblingFiles[i],initialFileName)){currentFileIndex=i;break;}
        initialFileName[0]=0;
    }
    display.setControlHide(image);
    display.refreshControl(image);
    display.setControlText(infoTextBox,"");
    display.setControlShow(infoTextBox);
    const char* labels[8]={"SD root","Open","Up","Previous","Next","","Refresh","Exit"};
    for(int i=0;i<8;i++){
        display.setControlText(label[i],labels[i]);
        display.setControlColors(label[i],display.getTheme().activeButtonLabelsColors);
        display.refreshControl(label[i]);
    }
    cinemaDrawBrowser();
}

void cInfoViewer::cinemaDrawBrowser()
{
    snprintf(titleText,sizeof(titleText),"Cinema /%.51s",currentDir);
    titleBar->setTitle(titleText);
    snprintf(cinemaStatus,sizeof(cinemaStatus),"%d movies",filesCount-cinemaFolderCount);
    titleBar->showRightLabel(true);
    titleBar->setRightLabel(cinemaStatus);
    char* win=viewWindowBuf();
    size_t used=0;
    int first=(currentFileIndex/9)*9;
    if(!filesCount){
        snprintf(win,3072,"No movies or folders here.\nPress SD root to browse the card.\nMovies must have the .tcv extension.");
    } else {
        for(int i=first;i<filesCount && i<first+9;i++){
            int n=snprintf(win+used,3072-used,"%s %s %.48s\n",
                  i==currentFileIndex?">>":"  ",i<cinemaFolderCount?"[DIR]":"[FILM]",
                  siblingFiles[i]+(i<cinemaFolderCount && siblingFiles[i][0]=='/'));
            if(n<0 || size_t(n)>=3072-used) break;
            used+=size_t(n);
        }
    }
    display.setControlText(infoTextBox,win);
    display.setControlShow(infoTextBox);
    display.refreshControl(infoTextBox);
}

void cInfoViewer::cinemaMove(int delta)
{
    if(!cinemaBrowsing || !filesCount) return;
    currentFileIndex=clamp(currentFileIndex+delta,0,filesCount-1);
    cinemaDrawBrowser();
}

void cInfoViewer::cinemaArrow(int delta)
{
    if(cinemaBrowsing) cinemaMove(delta);
    else cinemaSeek(delta*5);
}

void cInfoViewer::cinemaParent()
{
    char* slash=strrchr(currentDir,'/');
    if(slash) *slash=0;
    else currentDir[0]=0;
    cinemaBrowse(false);
}

void cInfoViewer::cinemaOpenSelected()
{
    if(!cinemaBrowsing || !filesCount) return;
    const char* name=siblingFiles[currentFileIndex];
    if(currentFileIndex<cinemaFolderCount){
        char path[kMaxFilePathLen+1]{};
        if(FileOpsWorker::joinPath(currentDir,name,path,sizeof(path))){
            polystrncpy(currentDir,path,sizeof(currentDir));
            cinemaBrowse(false);
        }
    } else {
        polystrncpy(initialFileName,name,sizeof(initialFileName));
        startCinema();
    }
}
