#include "keypad_hw.h"
#include <M5Dial.h>
#include "expander_config.h"

namespace {

constexpr uint8_t  ADDR = 0x20;
constexpr uint32_t FREQ = 400000;

// Register addresses assume the power-on default IOCON.BANK = 0 (paired
// A/B registers, sequential addressing). Nothing here changes IOCON.
constexpr uint8_t IODIRA = 0x00, IODIRB = 0x01;
constexpr uint8_t IPOLA  = 0x02, IPOLB  = 0x03;
constexpr uint8_t GPPUA  = 0x0C, GPPUB  = 0x0D;  // GPPUA..GPIOB = 0x0C..0x13
constexpr uint8_t GPIOA  = 0x12;

// Bit 7 of each port stays output: GPA7/GPB7 cannot be read on the MCP23017.
constexpr uint8_t INPUTS = kExpanderInputs;

bool busStarted = false;

bool writeReg(uint8_t reg, uint8_t val) {
    return M5.Ex_I2C.writeRegister8(ADDR, reg, val, FREQ);
}

}  // namespace

bool keypadHwBegin() {
    // Ex_I2C is Port A (SDA G13, SCL G15) and a different peripheral than
    // In_I2C (RTC); M5Dial.begin(cfg, true, false) does not start it.
    // Start it only once: begin() on an initialised port releases and
    // re-initialises it.
    if (!busStarted) {
        M5.Ex_I2C.begin();
        busStarted = true;
    }
    // The first write doubles as the probe: a missing device NACKs and the
    // call returns false after about one transaction time.
    return writeReg(IODIRA, INPUTS)
        && writeReg(IODIRB, INPUTS)
        && writeReg(IPOLA, INPUTS)   // inverted: pressed (low) reads as 1
        && writeReg(IPOLB, INPUTS)
        && writeReg(GPPUA, INPUTS)   // pull-ups on, keys pull to GND
        && writeReg(GPPUB, INPUTS);
}

KeypadRead keypadHwRead(uint16_t& mask) {
    // One transaction: 0x0C..0x13 via the auto-incrementing address pointer
    // (sequential operation, IOCON.BANK = 0, SEQOP = 0 by default):
    // GPPUA, GPPUB, INTFA, INTFB, INTCAPA, INTCAPB, GPIOA, GPIOB.
    // The pull-up registers double as a check that the configuration
    // survived: a silent power-on reset leaves them at 0.
    uint8_t buf[8] = {};
    if (!M5.Ex_I2C.readRegister(ADDR, GPPUA, buf, sizeof(buf), FREQ))
        return KeypadRead::Nack;
    if (expanderConfigLost(buf[0], buf[1])) return KeypadRead::NeedsReconfig;
    mask = static_cast<uint16_t>((buf[6] & 0x7F) | ((buf[7] & 0x03) << 7));
    return KeypadRead::Ok;
}
