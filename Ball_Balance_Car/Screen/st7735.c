#include "st7735.h"
#include "ti_msp_dl_config.h"

#define CMD_SWRESET (0x01U)
#define CMD_SLPOUT  (0x11U)
#define CMD_NORON   (0x13U)
#define CMD_INVOFF  (0x20U)
#define CMD_DISPON  (0x29U)
#define CMD_CASET   (0x2AU)
#define CMD_RASET   (0x2BU)
#define CMD_RAMWR   (0x2CU)
#define CMD_MADCTL  (0x36U)
#define CMD_COLMOD  (0x3AU)

#define ST7735_BLOCK_ROWS     (4U)
#define ST7735_QUEUE_CAPACITY (4U)
#define ST7735_GLYPH_WIDTH    (5U)
#define ST7735_GLYPH_HEIGHT   (7U)
#define ST7735_GLYPH_SPACING  (1U)
#define ST7735_DMA_BUFFER_SIZE \
    (ST7735_WIDTH * ST7735_BLOCK_ROWS * 2U)
#define ST7735_DMA_INTERRUPT_MASK \
    ((uint32_t)DL_DMA_INTERRUPT_CHANNEL0 << DMA_ScreenTx_CHAN_ID)

typedef enum {
    JOB_FILL,
    JOB_TEXT,
    JOB_RLE
} St7735JobType;

typedef struct {
    St7735JobType type;
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    union {
        uint16_t fillColor;
        struct {
            uint16_t foreground;
            uint16_t background;
            uint8_t scale;
            uint8_t length;
            char text[ST7735_TEXT_MAX_LENGTH + 1U];
        } text;
        struct {
            const uint16_t *palette;
            const uint8_t *data;
            uint32_t length;
        } rle;
    } payload;
} St7735Job;

typedef enum {
    STATE_IDLE,
    STATE_PREPARE_BLOCK,
    STATE_WAIT_COMMANDS_IDLE,
    STATE_WAIT_DMA,
    STATE_WAIT_SPI_IDLE
} St7735State;

/* 5 columns per printable ASCII character, from space (0x20) through '~'. */
static const uint8_t gFont5x7[][5] = {
    {0,0,0,0,0},{0,0,95,0,0},{0,7,0,7,0},{20,127,20,127,20},{36,42,127,42,18},{35,19,8,100,98},{54,73,85,34,80},{0,5,3,0,0},
    {0,28,34,65,0},{0,65,34,28,0},{20,8,62,8,20},{8,8,62,8,8},{0,80,48,0,0},{8,8,8,8,8},{0,96,96,0,0},{32,16,8,4,2},
    {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
    {54,73,73,73,54},{6,73,73,41,30},{0,54,54,0,0},{0,86,54,0,0},{8,20,34,65,0},{20,20,20,20,20},{0,65,34,20,8},{2,1,81,9,6},
    {50,73,121,65,62},{126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},
    {127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
    {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},
    {99,20,8,20,99},{3,4,120,4,3},{97,81,73,69,67},{0,127,65,65,0},{2,4,8,16,32},{0,65,65,127,0},{4,2,1,2,4},{64,64,64,64,64},
    {0,1,2,4,0},{32,84,84,84,120},{127,72,68,68,56},{56,68,68,68,32},{56,68,68,72,127},{56,84,84,84,24},{8,126,9,1,2},{12,82,82,82,62},
    {127,8,4,4,120},{0,68,125,64,0},{32,64,68,61,0},{127,16,40,68,0},{0,65,127,64,0},{124,4,24,4,120},{124,8,4,4,120},{56,68,68,68,56},
    {124,20,20,20,8},{8,20,20,24,124},{124,8,4,4,8},{72,84,84,84,32},{4,63,68,64,32},{60,64,64,32,124},{28,32,64,32,28},{60,64,48,64,60},
    {68,40,16,40,68},{12,80,80,80,60},{68,100,84,76,68},{0,8,54,65,0},{0,0,127,0,0},{0,65,54,8,0},{16,8,8,16,8}
};

static St7735Job gQueue[ST7735_QUEUE_CAPACITY];
static St7735Job gActiveJob;
static uint8_t gDmaBuffer[ST7735_DMA_BUFFER_SIZE];
static uint8_t gQueueHead;
static uint8_t gQueueTail;
static uint8_t gQueueCount;
static uint16_t gCurrentRow;
static uint16_t gBlockRows;
static uint32_t gRleIndex;
static uint16_t gRleRunRemaining;
static uint16_t gRleColor;
static volatile bool gDmaDone;
volatile uint32_t gSt7735DmaIrqCompletions;
volatile uint32_t gSt7735DmaPolledCompletions;
static bool gHasActiveJob;
static St7735State gState;

static void delayMilliseconds(uint32_t milliseconds)
{
    while (milliseconds-- != 0U) {
        delay_cycles(CPUCLK_FREQ / 1000U);
    }
}

static void writeByte(uint8_t value)
{
    DL_SPI_transmitDataBlocking8(SPI_Screen_INST, value);
}

static void writeCommand(uint8_t command)
{
    DL_GPIO_clearPins(GPIO_LCD_PORT, GPIO_LCD_LCD_DC_PIN);
    writeByte(command);
}

static void writeData(const uint8_t *data, uint32_t length)
{
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_DC_PIN);
    while (length-- != 0U) {
        writeByte(*data++);
    }
}

static void writeCommandWithData(uint8_t command, const uint8_t *data,
                                 uint32_t length)
{
    writeCommand(command);
    if (length != 0U) {
        writeData(data, length);
    }
}

static void setAddressWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint8_t columnRange[] = {(uint8_t)(x0 >> 8U), (uint8_t)x0,
                             (uint8_t)(x1 >> 8U), (uint8_t)x1};
    uint8_t rowRange[] = {(uint8_t)(y0 >> 8U), (uint8_t)y0,
                          (uint8_t)(y1 >> 8U), (uint8_t)y1};

    writeCommandWithData(CMD_CASET, columnRange, sizeof(columnRange));
    writeCommandWithData(CMD_RASET, rowRange, sizeof(rowRange));
    writeCommand(CMD_RAMWR);
}

static bool enqueueJob(const St7735Job *job)
{
    if (gQueueCount >= ST7735_QUEUE_CAPACITY) {
        return false;
    }

    gQueue[gQueueTail] = *job;
    gQueueTail = (uint8_t)((gQueueTail + 1U) % ST7735_QUEUE_CAPACITY);
    ++gQueueCount;
    return true;
}

static void startNextJob(void)
{
    gActiveJob = gQueue[gQueueHead];
    gQueueHead = (uint8_t)((gQueueHead + 1U) % ST7735_QUEUE_CAPACITY);
    --gQueueCount;
    gCurrentRow = 0U;
    gRleIndex = 0U;
    gRleRunRemaining = 0U;
    gRleColor = 0U;
    gHasActiveJob = true;
    gState = STATE_PREPARE_BLOCK;
}

static bool validateRleData(const uint8_t *data, uint32_t length,
                            uint32_t pixelCount)
{
    uint32_t index;
    uint32_t decodedPixels = 0U;

    for (index = 0U; index < length; ++index) {
        uint32_t runLength = data[index] >> 4U;

        if (runLength == 0U) {
            runLength = 16U;
        }
        if (runLength > (pixelCount - decodedPixels)) {
            return false;
        }
        decodedPixels += runLength;
    }
    return decodedPixels == pixelCount;
}

static uint16_t nextRleColor(void)
{
    if (gRleRunRemaining == 0U) {
        uint8_t entry = gActiveJob.payload.rle.data[gRleIndex++];

        gRleRunRemaining = (uint16_t)(entry >> 4U);
        if (gRleRunRemaining == 0U) {
            gRleRunRemaining = 16U;
        }
        gRleColor = gActiveJob.payload.rle.palette[entry & 0x0FU];
    }
    --gRleRunRemaining;
    return gRleColor;
}

static uint16_t textPixelColor(uint16_t localX, uint16_t localY)
{
    const uint8_t scale = gActiveJob.payload.text.scale;
    const uint16_t stride =
        (uint16_t)(ST7735_GLYPH_WIDTH * scale + ST7735_GLYPH_SPACING);
    const uint16_t characterIndex = localX / stride;
    const uint16_t xWithinCharacter = localX % stride;
    const char character = gActiveJob.payload.text.text[characterIndex];

    if (xWithinCharacter < (ST7735_GLYPH_WIDTH * scale)) {
        const uint8_t glyphColumn = (uint8_t)(xWithinCharacter / scale);
        const uint8_t glyphRow = (uint8_t)(localY / scale);
        const uint8_t *glyph =
            gFont5x7[(uint8_t)character - (uint8_t)' '];

        if ((glyph[glyphColumn] & (1U << glyphRow)) != 0U) {
            return gActiveJob.payload.text.foreground;
        }
    }
    return gActiveJob.payload.text.background;
}

static void renderBlock(void)
{
    uint16_t row;
    uint16_t column;
    uint32_t outputIndex = 0U;

    for (row = 0U; row < gBlockRows; ++row) {
        for (column = 0U; column < gActiveJob.width; ++column) {
            uint16_t color;

            switch (gActiveJob.type) {
                case JOB_FILL:
                    color = gActiveJob.payload.fillColor;
                    break;
                case JOB_TEXT:
                    color = textPixelColor(
                        column, (uint16_t)(gCurrentRow + row));
                    break;
                case JOB_RLE:
                default:
                    color = nextRleColor();
                    break;
            }
            gDmaBuffer[outputIndex++] = (uint8_t)(color >> 8U);
            gDmaBuffer[outputIndex++] = (uint8_t)color;
        }
    }
}

static bool submitText(uint16_t x, uint16_t y, const char *text,
                       uint16_t foreground, uint16_t background, uint8_t scale)
{
    St7735Job job;
    uint32_t textWidth;
    uint8_t length = 0U;

    if ((text == 0) || (scale == 0U)) {
        return false;
    }
    while (text[length] != '\0') {
        if ((length >= ST7735_TEXT_MAX_LENGTH) || (text[length] < ' ') ||
            (text[length] > '~')) {
            return false;
        }
        ++length;
    }
    if (length == 0U) {
        return false;
    }

    textWidth = (uint32_t)length *
                    (ST7735_GLYPH_WIDTH * scale + ST7735_GLYPH_SPACING) -
                ST7735_GLYPH_SPACING;
    if ((x >= ST7735_WIDTH) || (y >= ST7735_HEIGHT) ||
        (textWidth > (ST7735_WIDTH - x)) ||
        ((uint32_t)ST7735_GLYPH_HEIGHT * scale >
         (uint32_t)(ST7735_HEIGHT - y))) {
        return false;
    }

    job.type = JOB_TEXT;
    job.x = x;
    job.y = y;
    job.width = (uint16_t)textWidth;
    job.height = (uint16_t)(ST7735_GLYPH_HEIGHT * scale);
    job.payload.text.foreground = foreground;
    job.payload.text.background = background;
    job.payload.text.scale = scale;
    job.payload.text.length = length;
    for (uint8_t index = 0U; index <= length; ++index) {
        job.payload.text.text[index] = text[index];
    }
    return enqueueJob(&job);
}

void St7735_init(void)
{
    static const uint8_t frameControl[] = {0x01U, 0x2CU, 0x2DU};
    static const uint8_t frameControl3[] = {0x01U, 0x2CU, 0x2DU, 0x01U, 0x2CU, 0x2DU};
    static const uint8_t inversionControl[] = {0x07U};
    static const uint8_t powerControl1[] = {0xA2U, 0x02U, 0x84U};
    static const uint8_t powerControl2[] = {0xC5U};
    static const uint8_t powerControl3[] = {0x0AU, 0x00U};
    static const uint8_t powerControl4[] = {0x8AU, 0x2AU};
    static const uint8_t powerControl5[] = {0x8AU, 0xEEU};
    static const uint8_t vcomControl[] = {0x0EU};
    static const uint8_t colorMode[] = {0x05U};
    /* This panel needs RGB order; BGR would swap red and blue. */
    static const uint8_t memoryAccessControl[] = {0xC0U};
    static const uint8_t gammaPositive[] = {0x02U,0x1CU,0x07U,0x12U,0x37U,0x32U,0x29U,0x2DU,0x29U,0x25U,0x2BU,0x39U,0x00U,0x01U,0x03U,0x10U};
    static const uint8_t gammaNegative[] = {0x03U,0x1DU,0x07U,0x06U,0x2EU,0x2CU,0x29U,0x2DU,0x2EU,0x2EU,0x37U,0x3FU,0x00U,0x00U,0x02U,0x10U};

    SYSCFG_DL_init();
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_CS_PIN | GPIO_LCD_LCD_DC_PIN);
    /*
     * A physical board reset can release the MCU before the LCD supply and
     * reset line have fully settled.  Give the panel a stable high level
     * before issuing a complete hardware reset pulse.
     */
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_RES_PIN);
    delayMilliseconds(50U);
    DL_GPIO_clearPins(GPIO_LCD_PORT, GPIO_LCD_LCD_RES_PIN);
    delayMilliseconds(50U);
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_RES_PIN);
    delayMilliseconds(150U);
    DL_GPIO_clearPins(GPIO_LCD_PORT, GPIO_LCD_LCD_CS_PIN);
    writeCommand(CMD_SWRESET); delayMilliseconds(150U);
    writeCommand(CMD_SLPOUT); delayMilliseconds(500U);
    writeCommandWithData(0xB1U, frameControl, sizeof(frameControl));
    writeCommandWithData(0xB2U, frameControl, sizeof(frameControl));
    writeCommandWithData(0xB3U, frameControl3, sizeof(frameControl3));
    writeCommandWithData(0xB4U, inversionControl, sizeof(inversionControl));
    writeCommandWithData(0xC0U, powerControl1, sizeof(powerControl1));
    writeCommandWithData(0xC1U, powerControl2, sizeof(powerControl2));
    writeCommandWithData(0xC2U, powerControl3, sizeof(powerControl3));
    writeCommandWithData(0xC3U, powerControl4, sizeof(powerControl4));
    writeCommandWithData(0xC4U, powerControl5, sizeof(powerControl5));
    writeCommandWithData(0xC5U, vcomControl, sizeof(vcomControl));
    writeCommand(CMD_INVOFF);
    writeCommandWithData(CMD_MADCTL, memoryAccessControl, sizeof(memoryAccessControl));
    writeCommandWithData(CMD_COLMOD, colorMode, sizeof(colorMode));
    writeCommandWithData(0xE0U, gammaPositive, sizeof(gammaPositive));
    writeCommandWithData(0xE1U, gammaNegative, sizeof(gammaNegative));
    writeCommand(CMD_NORON); delayMilliseconds(10U);
    writeCommand(CMD_DISPON); delayMilliseconds(100U);

    gQueueHead = 0U;
    gQueueTail = 0U;
    gQueueCount = 0U;
    gCurrentRow = 0U;
    gBlockRows = 0U;
    gDmaDone = false;
    gSt7735DmaIrqCompletions = 0U;
    gSt7735DmaPolledCompletions = 0U;
    gHasActiveJob = false;
    gState = STATE_IDLE;

    DL_DMA_disableChannel(DMA, DMA_ScreenTx_CHAN_ID);
    DL_SPI_enableDMATransmitEvent(SPI_Screen_INST);
    DL_DMA_clearInterruptStatus(DMA, ST7735_DMA_INTERRUPT_MASK);
    NVIC_ClearPendingIRQ(DMA_INT_IRQn);
    NVIC_EnableIRQ(DMA_INT_IRQn);
}

bool St7735_fillScreen(uint16_t color)
{
    return St7735_fillRect(0U, 0U, ST7735_WIDTH, ST7735_HEIGHT, color);
}

bool St7735_fillRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                     uint16_t color)
{
    St7735Job job;

    if ((width == 0U) || (height == 0U) || (x >= ST7735_WIDTH) ||
        (y >= ST7735_HEIGHT)) {
        return false;
    }
    if (width > (ST7735_WIDTH - x)) {
        width = ST7735_WIDTH - x;
    }
    if (height > (ST7735_HEIGHT - y)) {
        height = ST7735_HEIGHT - y;
    }

    job.type = JOB_FILL;
    job.x = x;
    job.y = y;
    job.width = width;
    job.height = height;
    job.payload.fillColor = color;
    return enqueueJob(&job);
}

bool St7735_drawRleImage(uint16_t x, uint16_t y, uint16_t width,
                         uint16_t height, const uint16_t *palette,
                         const uint8_t *rleData, uint32_t rleLength)
{
    St7735Job job;
    uint32_t pixelCount;

    if ((width == 0U) || (height == 0U) || (palette == 0) ||
        (rleData == 0) || (rleLength == 0U) || (x >= ST7735_WIDTH) ||
        (y >= ST7735_HEIGHT) || (width > (ST7735_WIDTH - x)) ||
        (height > (ST7735_HEIGHT - y))) {
        return false;
    }
    pixelCount = (uint32_t)width * height;
    if (!validateRleData(rleData, rleLength, pixelCount)) {
        return false;
    }

    job.type = JOB_RLE;
    job.x = x;
    job.y = y;
    job.width = width;
    job.height = height;
    job.payload.rle.palette = palette;
    job.payload.rle.data = rleData;
    job.payload.rle.length = rleLength;
    return enqueueJob(&job);
}

bool St7735_drawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    return St7735_fillRect(x, y, 1U, 1U, color);
}

bool St7735_drawChar(uint16_t x, uint16_t y, char character,
                     uint16_t foreground, uint16_t background, uint8_t scale)
{
    char text[] = {character, '\0'};

    return submitText(x, y, text, foreground, background, scale);
}

bool St7735_drawString(uint16_t x, uint16_t y, const char *text,
                       uint16_t foreground, uint16_t background, uint8_t scale)
{
    return submitText(x, y, text, foreground, background, scale);
}

void St7735_process(void)
{
    switch (gState) {
        case STATE_IDLE:
            if (gQueueCount != 0U) {
                startNextJob();
            }
            break;

        case STATE_PREPARE_BLOCK:
            gBlockRows = (uint16_t)(gActiveJob.height - gCurrentRow);
            if (gBlockRows > ST7735_BLOCK_ROWS) {
                gBlockRows = ST7735_BLOCK_ROWS;
            }
            setAddressWindow(
                gActiveJob.x,
                (uint16_t)(gActiveJob.y + gCurrentRow),
                (uint16_t)(gActiveJob.x + gActiveJob.width - 1U),
                (uint16_t)(gActiveJob.y + gCurrentRow + gBlockRows - 1U));
            renderBlock();
            DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_DC_PIN);
            gState = STATE_WAIT_COMMANDS_IDLE;
            break;

        case STATE_WAIT_COMMANDS_IDLE:
            if (!DL_SPI_isBusy(SPI_Screen_INST)) {
                gDmaDone = false;
                DL_DMA_clearInterruptStatus(DMA, ST7735_DMA_INTERRUPT_MASK);
                DL_DMA_setSrcAddr(
                    DMA, DMA_ScreenTx_CHAN_ID, (uint32_t)&gDmaBuffer[0]);
                DL_DMA_setDestAddr(
                    DMA, DMA_ScreenTx_CHAN_ID,
                    (uint32_t)&SPI_Screen_INST->TXDATA);
                DL_DMA_setTransferSize(
                    DMA, DMA_ScreenTx_CHAN_ID,
                    (uint16_t)(gActiveJob.width * gBlockRows * 2U));
                DL_DMA_enableChannel(DMA, DMA_ScreenTx_CHAN_ID);
                gState = STATE_WAIT_DMA;
            }
            break;

        case STATE_WAIT_DMA:
            if (gDmaDone) {
                gState = STATE_WAIT_SPI_IDLE;
            } else if (DL_DMA_getRawInterruptStatus(
                           DMA, ST7735_DMA_INTERRUPT_MASK) != 0U) {
                uint32_t interruptState = __get_PRIMASK();

                /*
                 * A reset-edge race can leave the DMA completion pending
                 * without the ISR having run. Polling RIS prevents a
                 * permanent white-screen stall. Recheck while interrupts are
                 * masked so a late ISR cannot claim the same completion.
                 */
                __disable_irq();
                if (gDmaDone) {
                    gState = STATE_WAIT_SPI_IDLE;
                } else if (DL_DMA_getRawInterruptStatus(
                               DMA, ST7735_DMA_INTERRUPT_MASK) != 0U) {
                    DL_DMA_clearInterruptStatus(
                        DMA, ST7735_DMA_INTERRUPT_MASK);
                    NVIC_ClearPendingIRQ(DMA_INT_IRQn);
                    ++gSt7735DmaPolledCompletions;
                    gState = STATE_WAIT_SPI_IDLE;
                }
                if ((interruptState & 1U) == 0U) {
                    __enable_irq();
                }
            }
            break;

        case STATE_WAIT_SPI_IDLE:
            if (!DL_SPI_isBusy(SPI_Screen_INST)) {
                gCurrentRow = (uint16_t)(gCurrentRow + gBlockRows);
                if (gCurrentRow >= gActiveJob.height) {
                    gHasActiveJob = false;
                    gState = STATE_IDLE;
                } else {
                    gState = STATE_PREPARE_BLOCK;
                }
            }
            break;

        default:
            gState = STATE_IDLE;
            break;
    }
}

bool St7735_isBusy(void)
{
    return gHasActiveJob || (gQueueCount != 0U) || (gState != STATE_IDLE);
}

void DMA_IRQHandler(void)
{
    if (DL_DMA_getEnabledInterruptStatus(
            DMA, ST7735_DMA_INTERRUPT_MASK) != 0U) {
        DL_DMA_clearInterruptStatus(DMA, ST7735_DMA_INTERRUPT_MASK);
        gDmaDone = true;
        ++gSt7735DmaIrqCompletions;
    }
}
