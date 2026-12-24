#ifndef INTERFACE_INFOVIEWER_H_
#define INTERFACE_INFOVIEWER_H_

#include "config.h"
#include "core/modulesBase.h"

#include <cstdint>
#include "CinemaAvi.h"
#include "CinemaCapture.h"

class cInfoViewer : public ModuleBase
{
  public:
    virtual void update() override;
    virtual void start(uint32_t options) override;
    virtual void stop() override;

    virtual void initDisplayControls() override;
    virtual void destroyDisplayControls() override {}

    cInfoViewer() {}
    ~cInfoViewer() {}

    static bool isImageFile(const char* name);
    static bool isAnsiFile(const char* name);
    static bool isTextFile(const char* name);
    static bool isViewableFile(const char* name);
    static bool isCinemaFile(const char* name);
    bool cinemaMode = false;
    void cinemaButton(uint8_t button);
    void cinemaSeek(int seconds);
    void cinemaToggle();
    void openCinemaBrowser(ModuleBase* caller);
    void cinemaMove(int delta);
    void cinemaArrow(int delta);
    void cinemaEncoder(int delta);

    void openFile(const char* dirPath, const char* fileName, ModuleBase* callerModule);

    void setDefaultScreenFunct();
    void showDefaultScreen();

    enum class PageType : uint8_t
    {
        kNone = 0,
        kImage,
        kText,
        kAnsi,
    };

    void scanSiblingFiles();
    void refreshCurrentFile();
    void nextFile();
    void previousFile();
    void scrollText(int deltaLines);
    void closeViewer();

    PageType getCurrentFileType() const;
    bool isScrollablePage() const;

    char titleText[64]{};
    char scrollStatusText[24]{};

    strLabelData doubleArrow[2]{};
    strFrameData frameData{};

    hControl label[8]{};
    hControl bgLabel = -1;

    hControl image = -1;
    hControl infoTextBox = -1;

    int currentFileIndex = 0;
    int filesCount = 0;
    char** siblingFiles = nullptr;

    // Scrollable text / ANSI state (backed by externalRamScratchBuff)
    char* textFileBuf = nullptr;
    uint32_t* lineOffsets = nullptr;
    int totalTextLines = 0;
    int scrollLine = 0;

    // ANSI/CP437 SD-font renderer state (0 B permanent SDRAM)
    int ansiBlittedScroll = -1;
    const char* ansiLoadedFont = nullptr;
    uint8_t ansiRingHead = 0;
    uint8_t ansiCols = 80;
    bool ansiActive = false;
    bool ansiNeedsBlit = false;

    uint8_t refreshImageState = 0;

    char currentDir[kMaxFilePathLen + 1]{};
    char initialFileName[kMaxFileNameLen + 1]{};
    ModuleBase* returnModule = nullptr;

  private:
    bool cinemaBrowserEntry=false, cinemaBrowsing=false, cinemaAudioAttempted=false;
    int cinemaFolderCount=0;
    void cinemaBrowse(bool preserveSelection);
    void cinemaDrawBrowser();
    void cinemaOpenSelected();
    void cinemaParent();
    uint32_t cinemaAudioStartTick=0, cinemaAudioStartBytes=0;
    uint32_t cinemaByteRate=0;
    uint8_t cinemaVolume=40;
    bool cinemaVolumeMode=false,cinemaVolumeApplied=false,cinemaSampleCompatible=false;
    const char* cinemaAudioState="NO WAV";
    char cinemaVolumeText[16]{};
    void cinemaVolumeLabel();
    bool cinemaIsAvi=false;
    cinema_avi::Clip cinemaAvi{};
    cinema_avi::VideoCursor cinemaAviCursor{};
    void* cinemaFile = nullptr;
    uint32_t cinemaFrames=0, cinemaDue=0, cinemaShown=0, cinemaNext=0,
             cinemaTarget=0, cinemaLoaded=0;
    uint16_t cinemaFps=0;
    uint8_t cinemaFront=0;
    bool cinemaPlaying=false, cinemaLoading=false, cinemaPending=false, cinemaValid=false;
    char cinemaStatus[40]{};
    char cinemaWavePath[kMaxFilePathLen+1]{};
    char cinemaSamplePath[80]{};
    void* cinemaSampleIn=nullptr;
    void* cinemaSampleOut=nullptr;
    uint32_t cinemaWaveBytes=0,cinemaSampleLeft=0;
    bool cinemaHasAudio=false,cinemaAudioOwned=false,cinemaAudioPending=false,cinemaAudioNotice=false;
    void cinemaFindAudio(const char* path);
    void cinemaStopAudio();
    void cinemaStartAudio(uint32_t frame);
    bool cinemaRecording=false;
    uint32_t cinemaRecBegin=0,cinemaRecLast=0;
    cinema_capture::Export cinemaExport{};
    const char* cinemaRecNotice=nullptr;
    void cinemaToggleRecording();
    void cinemaFinishRecording();
    void cinemaUpdateExport();
    void cinemaCancelRecording();
    void cinemaStartSample();
    void cinemaUpdateSample();
    void cinemaEndSample(bool success);
    void startCinema();
    void updateCinema();
    void closeCinemaFile();
    void cinemaLabels();
    void cinemaError(const char* reason);
    bool loadAnsiFont(const char* sauceFontName);
    void blitAnsiViewport();
    void updateAnsiScrollLabel();
    void buildLineIndex();
    void refreshTextWindow();
    void updateActionButtons();
};

extern cInfoViewer infoViewer;

#endif /* INTERFACE_INFOVIEWER_H_ */
