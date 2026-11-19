#include "hal/ina226.h"
#include "main.h"

#define INA226_ADDRESS_MIN 0x40
#define INA226_ADDRESS_MAX 0x4F
#define INA226_CURRENT_LSB_MA 0.1f
#define INA226_CALIBRATION 2048
#define INA226_CONFIG_CONTINUOUS 0x4527
#define INA226_REG_CONFIG 0x00
#define INA226_REG_SHUNT 0x01
#define INA226_REG_BUS 0x02
#define INA226_REG_POWER 0x03
#define INA226_REG_CURRENT 0x04
#define INA226_REG_CALIBRATION 0x05

volatile ina226_report_t ina226_report;

static void delay_cycles(uint32_t cycles)
{
    uint32_t start = DWT->CYCCNT;
    while ((uint32_t)(DWT->CYCCNT - start) < cycles) {}
}

static void scl(uint8_t high)
{
    if (high) {
        GPIOB->BSRR = I2C_SCL_Pin;
        uint32_t start = DWT->CYCCNT;
        while ((GPIOB->IDR & I2C_SCL_Pin) == 0) {
            if ((uint32_t)(DWT->CYCCNT - start) > SystemCoreClock / 1000U) break;
        }
    } else {
        GPIOB->BRR = I2C_SCL_Pin;
    }
    delay_cycles(SystemCoreClock / 2000000U);
}

static void sda(uint8_t high)
{
    if (high) GPIOB->BSRR = I2C_SDA_Pin;
    else GPIOB->BRR = I2C_SDA_Pin;
    delay_cycles(SystemCoreClock / 2000000U);
}

static uint8_t read_sda(void)
{
    return (GPIOB->IDR & I2C_SDA_Pin) != 0;
}

static void start_condition(void)
{
    sda(1);
    scl(1);
    sda(0);
    scl(0);
}

static void stop_condition(void)
{
    sda(0);
    scl(1);
    sda(1);
}

static uint8_t write_byte(uint8_t value)
{
    for (uint8_t bit = 0; bit < 8; ++bit) {
        sda((value & 0x80) != 0);
        scl(1);
        scl(0);
        value <<= 1;
    }
    sda(1);
    scl(1);
    uint8_t ack = !read_sda();
    scl(0);
    return ack;
}

static uint8_t read_byte(uint8_t ack)
{
    uint8_t value = 0;
    sda(1);
    for (uint8_t bit = 0; bit < 8; ++bit) {
        value <<= 1;
        scl(1);
        value |= read_sda();
        scl(0);
    }
    sda(!ack);
    scl(1);
    scl(0);
    return value;
}

static uint8_t software_ready(uint8_t address)
{
    start_condition();
    uint8_t ack = write_byte((uint8_t)(address << 1));
    stop_condition();
    return ack;
}

static HAL_StatusTypeDef software_read(I2C_HandleTypeDef *bus, uint8_t address, uint8_t reg, uint16_t *value)
{
    (void)bus;
    start_condition();
    if (!write_byte((uint8_t)(address << 1)) || !write_byte(reg)) {
        stop_condition();
        return HAL_ERROR;
    }
    start_condition();
    if (!write_byte((uint8_t)((address << 1) | 1))) {
        stop_condition();
        return HAL_ERROR;
    }
    *value = (uint16_t)read_byte(1) << 8;
    *value |= read_byte(0);
    stop_condition();
    return HAL_OK;
}

static HAL_StatusTypeDef software_write(I2C_HandleTypeDef *bus, uint8_t address, uint8_t reg, uint16_t value)
{
    (void)bus;
    start_condition();
    uint8_t ok = write_byte((uint8_t)(address << 1)) && write_byte(reg);
    ok = ok && write_byte((uint8_t)(value >> 8)) && write_byte((uint8_t)value);
    stop_condition();
    return ok ? HAL_OK : HAL_ERROR;
}

uint8_t ina226_scan(I2C_HandleTypeDef *bus, uint8_t *addresses, uint8_t capacity)
{
    (void)bus;
    uint8_t count = 0;
    for (uint8_t address = INA226_ADDRESS_MIN; address <= INA226_ADDRESS_MAX; ++address) {
        ina226_report.address_probed_mask |= (uint16_t)1 << (address - INA226_ADDRESS_MIN);
        ina226_report.address_status[address - INA226_ADDRESS_MIN] = software_ready(address) ? HAL_OK : HAL_ERROR;
        if (ina226_report.address_status[address - INA226_ADDRESS_MIN] == HAL_OK && count < capacity) {
            addresses[count] = address;
            ina226_report.found_address[count] = address;
            ++count;
        }
    }
    return count;
}

HAL_StatusTypeDef ina226_configure(I2C_HandleTypeDef *bus, uint8_t address)
{
    HAL_StatusTypeDef status = software_write(bus, address, INA226_REG_CONFIG, INA226_CONFIG_CONTINUOUS);
    if (status == HAL_OK) status = software_write(bus, address, INA226_REG_CALIBRATION, INA226_CALIBRATION);
    return status;
}

HAL_StatusTypeDef ina226_read(I2C_HandleTypeDef *bus, uint8_t address, ina226_sample_t *sample)
{
    uint16_t value;
    sample->address = address;
    sample->status = software_read(bus, address, INA226_REG_CONFIG, &sample->configuration);
    if (sample->status == HAL_OK) sample->status = software_read(bus, address, INA226_REG_SHUNT, &value);
    if (sample->status == HAL_OK) sample->shunt_raw = (int16_t)value;
    if (sample->status == HAL_OK) sample->status = software_read(bus, address, INA226_REG_BUS, &sample->bus_raw);
    if (sample->status == HAL_OK) sample->status = software_read(bus, address, INA226_REG_CURRENT, &value);
    if (sample->status == HAL_OK) sample->current_raw = (int16_t)value;
    if (sample->status == HAL_OK) sample->status = software_read(bus, address, INA226_REG_POWER, &sample->power_raw);
    if (sample->status == HAL_OK) {
        sample->shunt_uv = (int32_t)(sample->shunt_raw * 2.5f);
        sample->bus_mv = (uint32_t)(sample->bus_raw * 1.25f);
        sample->current_ma = (int32_t)(sample->current_raw * INA226_CURRENT_LSB_MA);
        sample->power_mw = (uint32_t)(sample->power_raw * INA226_CURRENT_LSB_MA * 25.0f);
    }
    return sample->status;
}
