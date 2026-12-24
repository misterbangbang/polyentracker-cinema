// Included by fInfoViewer.cpp: modal main-loop video extension for CE Original.
// Two RGB332 surfaces use the existing InfoViewer image region, never sample SDRAM.
bool cInfoViewer::isCinemaFile(const char* name)
{
#ifdef PLATFORM_IMX
    (void)name;
    return false;
#else
    return name && (FileBrowser::checkFilenameExtension(name, "tcv") || FileBrowser::checkFilenameExtension(name, "avi"));
#endif
}

void cInfoViewer::closeCinemaFile()
{
    cinemaCancelRecording();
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
    cinemaIsAvi=FileBrowser::checkFilenameExtension(initialFileName,"avi");
    cinemaAviCursor={};
    cinemaRecNotice=nullptr;
    cinemaShown=cinemaNext=cinemaLoaded=0;
    cinemaFront=0;
    cinemaValid=false;
    cinemaHasAudio=false;
    cinemaAudioNotice=false;
    cinemaWaveBytes=0;
    cinemaByteRate=0;
    cinemaSampleCompatible=false;
    cinemaVolumeMode=false;
    cinemaAudioState="NO WAV";
    cinemaVolume=mtConfig.general.previewVolume;
    if(!cinemaVolume) cinemaVolume=40;
    cinemaVolume=static_cast<uint8_t>(clamp(int(cinemaVolume),0,int(PREVIEW_VOLUME_MAX)));
    snprintf(titleText,sizeof(titleText),"Cinema 0.6: %.44s",initialFileName);
    titleBar->setTitle(titleText);
    display.setControlHide(infoTextBox);
    display.refreshControl(infoTextBox);
    display.setControlHide(image);
    display.setControlPosition(image,80,44);
    display.setControlStyle(image,controlStyleCinema | (cinemaIsAvi ? controlStyleTransformImg : 0));
    display.setControlData(image,nullptr);

    const char* labels[8]={"Restart","Play","Stop","-5 sec","+5 sec","","Vol","Movies"};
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
        cinemaError(cinemaIsAvi?"Cannot open AVI":"Cannot open TCV");
        return;
    }
    cinemaFile=handle;
    if(cinemaIsAvi){
        auto read=[&](uint32_t pos,void* data,uint32_t n){
            return fs->seekFile(pos,cinemaFile) && fs->readFile(data,n,cinemaFile)==int32_t(n);
        };
        if(!cinema_avi::parse(read,fs->getFileSize(cinemaFile),cinemaAvi)){
            cinemaError("AVI: MJPEG 320x180 / PCM");return;
        }
        if(InfoViewerJpegAddress<350000 || InfoViewerJpegAddress+2*cinema_avi::surface>900000){
            cinemaError("AVI display RAM unavailable");return;
        }
        cinemaFrames=cinemaAvi.frames;cinemaFps=cinemaAvi.fps;
        cinemaHasAudio=cinemaAvi.audioBytes!=0;
        cinemaWaveBytes=cinemaAvi.audioBytes;
        cinemaByteRate=cinema_avi::rate;
        cinemaAudioState=cinemaHasAudio?"PCM OK":"NO PCM";
        polystrncpy(cinemaWavePath,path,sizeof(cinemaWavePath));
    }else{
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
    }
    cinemaPlaying=false;
    cinemaPending=true;
    cinemaDue=platform->getTimer()->millis();
    cinemaLabels();
}

void cInfoViewer::cinemaLabels()
{
    if (!cinemaFile) return;
    const char* status=cinemaRecording?"REC":(cinemaIsAvi && cinemaSampleOut)?"Saving WAV":cinemaRecNotice?cinemaRecNotice:cinemaAudioState;
    snprintf(cinemaStatus,sizeof(cinemaStatus),"%s %lu/%lu s",
             status,
             static_cast<unsigned long>(cinemaShown/cinemaFps),
             static_cast<unsigned long>(cinemaFrames/cinemaFps));
    titleBar->showRightLabel(true);
    titleBar->setRightLabel(cinemaStatus);
    display.setControlText(label[1],cinemaPlaying?"Pause":"Play");
    display.refreshControl(label[1]);
    display.setControlText(label[5],cinemaIsAvi?(cinemaSampleOut?"Saving":cinemaRecording?"End REC":cinemaHasAudio?"REC":""):cinemaSampleCompatible?"Sample":"");
    display.refreshControl(label[5]);
    cinemaVolumeLabel();
}

void cInfoViewer::cinemaToggle()
{
    if (cinemaBrowsing) { cinemaOpenSelected(); return; }
    if (!cinemaFile) return;
    if(cinemaSampleOut && !cinemaIsAvi) return;
    if(cinemaRecording) cinemaFinishRecording();
    cinemaVolumeMode=false;
    if(cinemaPlaying){
        cinemaPlaying=false;
        cinemaStopAudio();
        cinemaLoading=false;
        cinemaPending=false;
    } else {
        cinemaPlaying=true;
        cinemaAudioNotice=false;
        if(!cinemaSampleOut) cinemaRecNotice=nullptr;
        if(cinemaHasAudio) cinemaAudioState=cinemaIsAvi?"PCM OK":"WAV OK";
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
    if(cinemaRecording){cinemaFinishRecording();return;}
    cinemaStopAudio();
    cinemaAudioNotice=false;
    if(cinemaHasAudio) cinemaAudioState=cinemaIsAvi?"PCM OK":"WAV OK";
    cinemaVolumeMode=false;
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
    if (button==interfaceButton7) {
        if(cinemaRecording){cinemaFinishRecording();return;}
        if(cinemaSampleOut && cinemaIsAvi) return;
        cinemaBrowse(false); return;
    }
    if (!cinemaFile || (cinemaSampleOut && !cinemaIsAvi)) return;
    if(cinemaIsAvi && button==interfaceButton5){cinemaToggleRecording();return;}
    if(cinemaSampleOut && (button==interfaceButton0 || button==interfaceButton3 || button==interfaceButton4)) return;
    if (button==interfaceButton6) {
        cinemaVolumeMode=!cinemaVolumeMode;
        cinemaVolumeLabel();
        return;
    }
    if (button==interfaceButton5) { cinemaStartSample(); return; }
    if (button==interfaceButton0) {
        if(cinemaRecording){cinemaFinishRecording();return;}
        cinemaVolumeMode=false;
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
        if(cinemaRecording) cinemaFinishRecording();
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
    if(cinemaSampleOut && !cinemaIsAvi){cinemaUpdateSample();return;}
    // The AVI exporter uses viewer scratch only outside a pending frame load.
    // While playing, limit it to one bounded step per update.
    if(cinemaIsAvi && cinemaSampleOut && !cinemaLoading && drv->isCoProEmpty()) cinemaUpdateExport();
    if(cinemaRecording && cinemaAudioOwned){
        auto* player=engine.getSdPlayer();
        if(player->cinemaPlaybackActive()){
            cinemaRecLast=std::max(cinemaRecLast,cinema_capture::position(player->cinemaPlaybackBytes(),cinemaWaveBytes));
        }
    }
    auto now=platform->getTimer()->millis();
    if (!cinemaLoading)
    {
        if (!display.isControlsRefreshProcessIdle() || !drv->isDisplayListWriteDone() ||
            drv->isDisplayListSwapPending() || !drv->isCoProEmpty() ||
            display.getImgLoadState()==1 || display.getImgLoadState()==2) return;
        if(!cinemaPending){
            if(!cinemaPlaying) return;
            if(cinemaAudioOwned){
                auto* player=engine.getSdPlayer();
                uint32_t position=player->cinemaPlaybackBytes();
                if(position!=cinemaAudioStartBytes){
                    cinemaAudioStartBytes=position;
                    cinemaAudioStartTick=now;
                }
                const bool stalled=uint32_t(now-cinemaAudioStartTick)>900;
                if(!player->cinemaPlaybackActive() || stalled){
                    bool completed=!stalled && cinema_sync::nearEnd(position,cinemaWaveBytes,cinemaByteRate);
                    if(cinemaRecording && completed) cinemaRecLast=cinemaWaveBytes;
                    cinemaStopAudio();
                    cinemaAudioAttempted=true;
                    cinemaAudioNotice=!completed;
                    cinemaAudioState=completed?"AUDIO END":"AUDIO STOP";
                    cinemaDue=now;
                    cinemaLabels();
                } else {
                    const uint32_t frame=cinema_sync::frameAt(position,cinemaByteRate,cinemaFps,cinemaFrames);
                    if(cinemaValid && cinemaShown+1>=cinemaFrames &&
                       cinema_sync::videoEnded(position,cinemaByteRate,cinemaFps,cinemaFrames)){
                        cinemaStopAudio();
                        cinemaPlaying=false;
                        cinemaLabels();
                        return;
                    }
                    if(cinemaValid && frame<=cinemaShown) return;
                    cinemaNext=frame;
                }
            }
            if(!cinemaAudioOwned){
                if(int32_t(now-cinemaDue)<0) return;
                if(cinemaValid && cinemaShown+1>=cinemaFrames){
                    cinemaStopAudio();
                    cinemaPlaying=false;
                    cinemaLabels();
                    return;
                }
            }
        }
        if (!cinemaIsAvi && !fs->seekFile(cinema_ce::offset(cinemaNext),cinemaFile))
        {
            cinemaError("SD seek failed"); return;
        }
        cinemaTarget=cinemaNext;
        cinemaLoaded=0;
        cinemaLoading=true;
        cinemaPending=false;
        cinemaDue=now+1000u/cinemaFps;
    }
    if(cinemaIsAvi){
        auto read=[&](uint32_t pos,void* ptr,uint32_t n){
            return fs->seekFile(pos,cinemaFile) && fs->readFile(ptr,n,cinemaFile)==int32_t(n);
        };
        cinema_avi::Chunk frame{};
        auto* data=tailBase();
        if(!cinema_avi::frame(read,cinemaAvi,cinemaAviCursor,cinemaTarget,frame) ||
           !read(frame.data,data,frame.size) || !cinema_avi::jpeg(data,frame.size)){
            cinemaError("AVI frame / JPEG invalid");return;
        }
        uint32_t padded=(frame.size+3)&~3u;
        memset(data+frame.size,0,padded-frame.size);
        uint32_t back=InfoViewerJpegAddress+uint32_t(cinemaFront^1)*cinema_avi::surface;
        if(!drv->decodeCinemaJpeg(data,padded,back)){
            cinemaError("FT812 JPEG error");return;
        }
    }else{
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
    }
    const bool newSecond=!cinemaValid || cinemaShown/cinemaFps!=cinemaTarget/cinemaFps;
    cinemaFront^=1;
    cinemaShown=cinemaTarget;
    cinemaValid=true;
    cinemaLoading=false;

    if (cinemaShown+1>=cinemaFrames) {

        cinemaNext=cinemaShown;
    } else cinemaNext=cinemaShown+1;
    display.setControlValue(image,InfoViewerJpegAddress+uint32_t(cinemaFront)*(cinemaIsAvi?cinema_avi::surface:cinema_ce::bytes));
    display.setControlShow(image);
    display.refreshControl(image);
    if(cinemaPlaying && cinemaHasAudio && !cinemaAudioOwned && !cinemaAudioAttempted) cinemaStartAudio(cinemaShown);
    if(newSecond || cinemaShown+1>=cinemaFrames) cinemaLabels();
}

void cInfoViewer::cinemaStopAudio()
{
    if(cinemaRecording) cinemaFinishRecording();
    cinemaAudioPending=false;
    cinemaAudioAttempted=false;
    if(cinemaAudioOwned){
        engine.getSdPlayer()->stop();
        cinemaAudioOwned=false;
    }
    if(cinemaVolumeApplied){
        engine.setPreviewVolume(mtConfig.general.previewVolume);
        cinemaVolumeApplied=false;
    }
    if(cinemaHasAudio && !cinemaAudioNotice) cinemaAudioState=cinemaIsAvi?"PCM OK":"WAV OK";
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
    if(!ok || !h){cinemaAudioNotice=true; cinemaAudioState="WAV OPEN ERR"; return;}
    uint8_t hdr[cinema_ce::wavHeader]{};
    cinemaSampleCompatible=fs->readFile(hdr,sizeof(hdr),h)==int32_t(sizeof(hdr)) &&
      cinema_ce::wavValid(hdr,fs->getFileSize(h),cinema_ce::audioLength(cinemaFrames,cinemaFps));
    strWavFileHeader wav{};
    // Use the very same parser as the CE SD preview player. Accept standard
    // PCM with extra RIFF chunks and lengths that differ from video.
    cinemaHasAudio=fs->seekFile(0,h) && readHeader(&wav,fs,h) &&
      wav.AudioFormat==wavFormatPCM && wav.bitsPerSample==16 &&
      (wav.numChannels==1 || wav.numChannels==2) &&
      wav.sampleRate==44100 && wav.blockAlign==wav.numChannels*2 &&
      wav.byteRate==wav.sampleRate*wav.blockAlign && wav.subchunk2Size>=wav.blockAlign;
    if(cinemaHasAudio){
        cinemaByteRate=wav.byteRate;
        cinemaWaveBytes=wav.subchunk2Size;
    }
    fs->closeFile(h);
    cinemaAudioNotice=!cinemaHasAudio;
    cinemaAudioState=cinemaHasAudio?"WAV OK":"WAV FORMAT";
}
void cInfoViewer::cinemaStartAudio(uint32_t frame)
{
    if(!cinemaHasAudio || !cinemaPlaying) return;
    cinemaAudioAttempted=true;
    cinemaAudioNotice=false;
    uint16_t fraction=0;
    if(!cinema_sync::seek(frame,cinemaByteRate,cinemaFps,cinemaWaveBytes,fraction)){
        cinemaAudioState="AUDIO END";
        cinemaLabels();
        return;
    }
    // Same physical mixer as file preview. Never start the musical sequencer.
    auto* player=engine.getSdPlayer();
    player->stop();
    engine.setPreviewVolume(cinemaVolume);
    cinemaVolumeApplied=true;
    if(player->play(cinemaWavePath,fraction,65535)){
        cinemaAudioOwned=true;
        cinemaAudioStartTick=platform->getTimer()->millis();
        cinemaAudioStartBytes=player->cinemaPlaybackBytes();
        cinemaAudioState="AUDIO ON";
    } else {
        engine.setPreviewVolume(mtConfig.general.previewVolume);
        cinemaVolumeApplied=false;
        cinemaAudioNotice=true;
        cinemaAudioState="AUDIO ERR";
        cinemaDue=platform->getTimer()->millis();
    }
    cinemaLabels();
}
void cInfoViewer::cinemaVolumeLabel()
{
    snprintf(cinemaVolumeText,sizeof(cinemaVolumeText),cinemaVolumeMode?"VOL %u*":"Vol %u",static_cast<unsigned>(cinemaVolume));
    display.setControlText(label[6],cinemaVolumeText);
    display.refreshControl(label[6]);
}
void cInfoViewer::cinemaEncoder(int delta)
{
    if(cinemaBrowsing){cinemaMove(delta);return;}
    if(cinemaVolumeMode){
        cinemaVolume=static_cast<uint8_t>(clamp(int(cinemaVolume)+delta,0,int(PREVIEW_VOLUME_MAX)));
        if(cinemaVolumeApplied) engine.setPreviewVolume(cinemaVolume);
        cinemaVolumeLabel();
        return;
    }
    cinemaSeek(delta);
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
// REC marks the playback interval. Export the original PCM, not the mixer
// (preview volume and unrelated sequencer audio are intentionally excluded).
void cInfoViewer::cinemaCancelRecording()
{
    cinemaRecording=false;
    cinemaRecBegin=cinemaRecLast=0;
    cinemaExport={};
    cinemaRecNotice=nullptr;
}
void cInfoViewer::cinemaToggleRecording()
{
    if(cinemaSampleOut) return;
    if(cinemaRecording){cinemaFinishRecording();return;}
    if(!cinemaIsAvi || !cinemaHasAudio || !cinemaPlaying || !cinemaAudioOwned ||
       !engine.getSdPlayer()->cinemaPlaybackActive()){
        cinemaRecNotice="Play audio first";cinemaLabels();return;
    }
    cinemaRecBegin=cinema_capture::position(engine.getSdPlayer()->cinemaPlaybackBytes(),cinemaWaveBytes);
    if(cinemaRecBegin>=cinemaWaveBytes) return;
    cinemaRecLast=cinemaRecBegin;
    cinemaRecNotice=nullptr;
    cinemaRecording=true;
    cinemaLabels();
}
void cInfoViewer::cinemaFinishRecording()
{
    if(!cinemaRecording) return;
    cinemaRecording=false;
    auto* player=engine.getSdPlayer();
    if(cinemaAudioOwned && player->cinemaPlaybackActive())
        cinemaRecLast=std::max(cinemaRecLast,cinema_capture::position(player->cinemaPlaybackBytes(),cinemaWaveBytes));
    const cinema_capture::Range range{cinemaRecBegin,cinemaRecLast};
    if(!cinemaExport.init(cinemaAvi,range)){
        cinemaRecNotice="No audio captured";cinemaLabels();return;
    }
    auto* fs=platform->getFileSystem();
    if(!fs || !fs->isSdCardInserted()){
        cinemaRecNotice="SD unavailable";cinemaLabels();return;
    }
    if(!fs->exists("/Samples")) fs->mkdir(0,"/Samples",true);
    if(!fs->exists("/Samples/Cinema")) fs->mkdir(0,"/Samples/Cinema",true);
    for(unsigned i=0;i<100;i++){
        snprintf(cinemaSamplePath,sizeof(cinemaSamplePath),"/Samples/Cinema/REC_%08lu_%02u.wav",
                 static_cast<unsigned long>(range.begin/2),i);
        if(fs->exists(cinemaSamplePath)) continue;
        auto [opened,out]=fs->openFile(cinemaSamplePath,FileSystem::FileOpenMode::kWriteCreateNew);
        if(opened && out) cinemaSampleOut=out;
        break;
    }
    if(!cinemaSampleOut){cinemaRecNotice="WAV create failed";cinemaLabels();return;}
    alignas(4) uint8_t h[cinema_ce::wavHeader]{};
    cinema_ce::makeWav(h,range.end-range.begin);
    if(fs->writeFile(h,sizeof(h),cinemaSampleOut)!=int32_t(sizeof(h))){
        cinemaEndSample(false);cinemaRecNotice="WAV write failed";
    }else cinemaRecNotice=nullptr;
    cinemaLabels();
}
void cInfoViewer::cinemaUpdateExport()
{
    auto* fs=platform->getFileSystem();
    auto read=[&](uint32_t pos,void* ptr,uint32_t n){
        return fs->seekFile(pos,cinemaFile) && fs->readFile(ptr,n,cinemaFile)==int32_t(n);
    };
    auto* data=tailBase();
    uint32_t n=0;
    if(!cinemaExport.step(read,cinemaAvi,data,4096,n) ||
       (n && fs->writeFile(data,n,cinemaSampleOut)!=int32_t(n))){
        cinemaEndSample(false);cinemaRecNotice="WAV save failed";cinemaLabels();return;
    }
    if(!cinemaExport.left){
        cinemaEndSample(true);cinemaRecNotice="WAV saved";cinemaLabels();
    }
}
void cInfoViewer::cinemaStartSample()
{
    if(!cinemaSampleCompatible || !cinemaValid || cinemaSampleOut) return;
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
    snprintf(titleText,sizeof(titleText),"Cinema 0.6 /%.47s",currentDir);
    titleBar->setTitle(titleText);
    snprintf(cinemaStatus,sizeof(cinemaStatus),"%d movies",filesCount-cinemaFolderCount);
    titleBar->showRightLabel(true);
    titleBar->setRightLabel(cinemaStatus);
    char* win=viewWindowBuf();
    size_t used=0;
    int first=(currentFileIndex/9)*9;
    if(!filesCount){
        snprintf(win,3072,"No movies or folders here.\nPress SD root to browse the card.\nMovies: TCV or AVI (MJPEG).");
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
