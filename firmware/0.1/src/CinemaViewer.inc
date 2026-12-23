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
    cinemaShown=cinemaNext=cinemaLoaded=0;
    cinemaFront=0;
    cinemaValid=false;
    snprintf(titleText,sizeof(titleText),"Cinema: %.48s",initialFileName);
    titleBar->setTitle(titleText);
    display.setControlHide(infoTextBox);
    display.setControlHide(image);
    display.setControlPosition(image,80,44);
    display.setControlStyle(image,controlStyleCinema);
    display.setControlData(image,nullptr);

    const char* labels[8]={"","Pause","Stop","-5 sec","+5 sec","","","Back"};
    for (uint8_t i=0;i<8;i++)
    {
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
    cinemaPlaying=cinemaPending=true;
    cinemaDue=platform->getTimer()->millis();
    cinemaLabels();
}

void cInfoViewer::cinemaLabels()
{
    if (!cinemaFile) return;
    snprintf(cinemaStatus,sizeof(cinemaStatus),"%lu/%lu s",
             static_cast<unsigned long>(cinemaShown/cinemaFps),
             static_cast<unsigned long>(cinemaFrames/cinemaFps));
    titleBar->showRightLabel(true);
    titleBar->setRightLabel(cinemaStatus);
    display.setControlText(label[1],cinemaPlaying?"Pause":"Play");
    display.refreshControl(label[1]);
}

void cInfoViewer::cinemaToggle()
{
    if (!cinemaFile) return;
    cinemaPlaying=!cinemaPlaying;
    if (cinemaPlaying && cinemaValid && cinemaShown+1==cinemaFrames)
    {
        cinemaNext=0;
        cinemaPending=true;
        cinemaLoading=false;
    }
    cinemaLabels();
}

void cInfoViewer::cinemaSeek(int seconds)
{
    if (!cinemaFile) return;
    int64_t frame=int64_t(cinemaValid?cinemaShown:0)+int64_t(seconds)*cinemaFps;
    if (frame<0) frame=0;
    if (frame>=cinemaFrames) frame=cinemaFrames-1;
    cinemaNext=static_cast<uint32_t>(frame);
    cinemaPending=true;
    cinemaLoading=false;
}

void cInfoViewer::cinemaButton(uint8_t button)
{
    if (button==interfaceButton7) { closeViewer(); return; }
    if (!cinemaFile) return;
    if (button==interfaceButton1 || button==interfaceButtonPlay) cinemaToggle();
    else if (button==interfaceButton2)
    {
        cinemaPlaying=false;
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
    auto now=platform->getTimer()->millis();
    if (!cinemaLoading)
    {
        if (!cinemaPending && (!cinemaPlaying || int32_t(now-cinemaDue)<0)) return;
        // Don't overwrite the previous front surface while a pending list still displays it.
        if (!display.isControlsRefreshProcessIdle() || !drv->isDisplayListWriteDone() ||
            drv->isDisplayListSwapPending() || !drv->isCoProEmpty() ||
            display.getImgLoadState()==1 || display.getImgLoadState()==2) return;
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
    cinemaFront^=1;
    cinemaShown=cinemaTarget;
    cinemaValid=true;
    cinemaLoading=false;
    if (cinemaShown+1>=cinemaFrames)
    {
        cinemaPlaying=false;
        cinemaNext=cinemaShown;
    }
    else cinemaNext=cinemaShown+1;
    display.setControlValue(image,InfoViewerJpegAddress+uint32_t(cinemaFront)*cinema_ce::bytes);
    display.setControlShow(image);
    display.refreshControl(image);
    cinemaLabels();
}
