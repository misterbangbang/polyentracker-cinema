#include "DisplayDriverImpl.h"
#include "FT812.h"

void DisplayDriverImpl::init()
{
    FT812_Init();
    FT812_setCMDOffsetPtr(&cmdOffset);
}

void DisplayDriverImpl::setPowerState(bool state)
{
    if (state)
    {
        MCU_set_runMode();
    }
    else
    {
        MCU_set_sleepMode();
    }
}

void DisplayDriverImpl::setBrightness(int value)
{
    EVE_MemWrite8(REG_PWM_DUTY, value);
}

void DisplayDriverImpl::setRotation(int value)
{
    EVE_MemWrite8(REG_ROTATE, value);
}

void DisplayDriverImpl::getImgProps(uint32_t& addr, uint32_t& width, uint32_t& height)
{
    uint16_t Reg_Cmd_Write_Offset;
    Reg_Cmd_Write_Offset = EVE_MemRead16(REG_CMD_WRITE);

    uint32_t ParameterAddr = ((Reg_Cmd_Write_Offset - 12) & 4095); // 12 bytes back
    addr = EVE_MemRead32((RAM_CMD + ParameterAddr));

    ParameterAddr = ((Reg_Cmd_Write_Offset - 8) & 4095); // 8 bytes back
    width = EVE_MemRead32((RAM_CMD + ParameterAddr));

    ParameterAddr = ((Reg_Cmd_Write_Offset - 4) & 4095); // 4 bytes back
    height = EVE_MemRead32((RAM_CMD + ParameterAddr));
}

uint32_t DisplayDriverImpl::getDisplayListOffset()
{
    return EVE_MemRead32(REG_CMD_DL);
}

void DisplayDriverImpl::IncCMDOffset(uint16_t value)
{
    cmdOffset = EVE_IncCMDOffset(cmdOffset, value);
}

void DisplayDriverImpl::WriteData32(uint32_t data)
{
    EVE_Write32(data);
}

void DisplayDriverImpl::beginCoProList()
{
    API_LIB_BeginCoProList();
}

void DisplayDriverImpl::beginCoProListNoCheck()
{
    API_LIB_BeginCoProListNoCheck();
}

void DisplayDriverImpl::endCoProList()
{
    API_LIB_EndCoProList();
}

void DisplayDriverImpl::awaitCoProEmpty()
{
    API_LIB_AwaitCoProEmpty();
}

uint8_t DisplayDriverImpl::isCoProEmpty()
{
    return API_LIB_IsCoProEmpty();
}

void DisplayDriverImpl::writeDataRAMG(const uint8_t* imgData,
                                      uint32_t dataSize,
                                      uint32_t destAddress)
{
    API_LIB_WriteDataRAMG(imgData, dataSize, destAddress);
}

void DisplayDriverImpl::writeFontRAMG(const uint8_t* imgData,
                                      uint32_t dataSize,
                                      uint32_t destAddress)
{
    API_LIB_WriteFontRAMG(imgData, dataSize, destAddress);
}

void DisplayDriverImpl::readDataRAMG(uint8_t* imgData, uint32_t dataSize, uint32_t sourceAddress)
{
    API_LIB_ReadDataRAMG(imgData, dataSize, sourceAddress);
}

void DisplayDriverImpl::readBackDataRAMG(uint8_t* imgData,
                                         uint32_t dataSize,
                                         uint32_t sourceAddress)
{
    API_LIB_ReadBackDataRAMG(imgData, dataSize, sourceAddress);
}

uint8_t DisplayDriverImpl::sendString(const char* string, uint32_t length)
{
    return API_SendString(string, length);
}

void DisplayDriverImpl::writeDataToCMD(const uint8_t* imgData, uint32_t totalDataSize)
{
    API_LIB_WriteDataToCMD(imgData, totalDataSize);
}

//========================================================================================================
void DisplayDriverImpl::writeDisplayList(uint32_t offset, const uint32_t* words, uint32_t count)
{
    MCU_CSlow();
    EVE_AddrForWr(RAM_DL + offset);
    for (uint32_t i = 0; i < count; i++)
    {
        EVE_Write32(words[i]);
    }
    MCU_CShigh();
}

void DisplayDriverImpl::swapDisplayList()
{
    EVE_MemWrite8(REG_DLSWAP, DLSWAP_FRAME);
}

bool DisplayDriverImpl::isDisplayListSwapPending()
{
    return EVE_MemRead8(REG_DLSWAP) != 0;
}


// Bounded one-frame hardware decode; use RAM_G as a media FIFO, not the
// unbounded normal JPEG command-stream uploader. Caller owns the image RAM.
bool DisplayDriverImpl::decodeCinemaJpeg(const uint8_t* data, uint32_t size, uint32_t dest)
{
    constexpr uint32_t fifo=900000, capacity=65536, surface=320*180*2;
    if(!data || !size || size>60000 || (size&3) || dest<350000 ||
       dest>fifo-surface) return false;
    auto reset=[&](){
        EVE_MemWrite32(REG_CPURESET,1);
        EVE_MemWrite32(REG_CMD_READ,0);
        EVE_MemWrite32(REG_CMD_WRITE,0);
        EVE_MemWrite32(REG_CPURESET,0);
        cmdOffset=0;
    };
    auto wait=[&](){
        for(uint32_t i=0;i<30000;i++){
            uint32_t r=EVE_MemRead32(REG_CMD_READ);
            if(r==0xfff)break;
            if(r==EVE_MemRead32(REG_CMD_WRITE)){cmdOffset=uint16_t(r);return true;}
        }
        reset();return false;
    };
    auto command=[&](uint32_t a,uint32_t b,uint32_t c){
        const uint32_t words[3]={a,b,c};
        for(uint32_t v : words){
            EVE_MemWrite32(RAM_CMD+cmdOffset,v);
            cmdOffset=(cmdOffset+4)&4095;
        }
        EVE_MemWrite32(REG_CMD_WRITE,cmdOffset);
        return wait();
    };
    if(!wait())return false;
    if(!command(0xffffff39u,fifo,capacity))return false; // CMD_MEDIAFIFO
    for(uint32_t i=0;i<size;i+=4096){
        uint32_t n=size-i<4096?size-i:4096;
        writeDataRAMG(data+i,n,fifo+i);
    }
    EVE_MemWrite32(REG_MEDIAFIFO_WRITE,size);
    return command(0xffffff24u,dest,16u|2u); // CMD_LOADIMAGE, MEDIAFIFO | NODL
}
