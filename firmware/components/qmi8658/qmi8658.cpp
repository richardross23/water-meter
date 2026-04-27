#include "qmi8658.h"

#include "esphome/core/log.h"
#include "esphome/components/i2c/i2c_bus_esp_idf.h"

// #include <Arduino.h>
// #include <Wire.h>
#include "SensorQMI8658.hpp"                    
#include <cmath>

/* Shoudl not be needed anymore, but keep in case explicit pins are needed */
// #define I2C_SDA       11
// #define I2C_SCL       12

namespace esphome {
namespace qmi8658 {

static const char *TAG = "qmi8658";

void QMI8658Component::setup() {
#if defined(ARDUINO)
    /* Use explicit pins */ 
    // if (!qmi8658.begin(Wire, QMI8658_L_SLAVE_ADDRESS, I2C_SDA, I2C_SCL)) {
    if (!qmi8658.begin(Wire, QMI8658_L_SLAVE_ADDRESS)) {
        ESP_LOGE(TAG, "Failed to find QMI8658 - check your wiring!");
    }
#elif defined(ESP_PLATFORM)
    i2c::IDFI2CBus *idf_bus = static_cast<i2c::IDFI2CBus*>(this->bus_);
// #ifdef CONFIG_SENSORLIB_ESP_IDF_NEW_API
//     /* New API syntax, define CONFIG_SENSORLIB_ESP_IDF_NEW_API */
//     if (!qmi8658.begin(idf_bus->bus_, QMI8658_L_SLAVE_ADDRESS) {
//         ESP_LOGE(TAG, "Failed to find QMI8658 - check your wiring!");
//     }
// #else
    /* Use explicit pins */ 
    // if (!qmi8658.begin((i2c_port_t)(idf_bus->get_port()), QMI8658_L_SLAVE_ADDRESS, I2C_SDA, I2C_SCL)) {
    if (!qmi8658.begin((i2c_port_t)(idf_bus->get_port()), QMI8658_L_SLAVE_ADDRESS)) {
        ESP_LOGE(TAG, "Failed to find QMI8658 - check your wiring!");
    }
// #endif  //CONFIG_SENSORLIB_ESP_IDF_NEW_API
#endif  // PLATFORM

    ESP_LOGI(TAG, "Device ID: %x",qmi8658.getChipID());

    if (this->wom_enabled_) {
        // Wake-on-Motion mode: chip resets, configures itself to watch accel
        // at low-power ODR, raises the chosen INT pin when delta exceeds
        // threshold. Stops here — no polling, no data output, no further
        // I²C traffic until we explicitly disable WoM.
        SensorQMI8658::IntPin pin = (this->wom_pin_num_ == 2)
            ? SensorQMI8658::IntPin::INTERRUPT_PIN_2
            : SensorQMI8658::IntPin::INTERRUPT_PIN_1;
        if (this->interrupt_pin_1_ != nullptr) this->interrupt_pin_1_->setup();
        if (this->interrupt_pin_2_ != nullptr) this->interrupt_pin_2_->setup();
        bool ok = qmi8658.configWakeOnMotion(
            this->wom_threshold_,
            SensorQMI8658::ACC_ODR_LOWPOWER_128Hz,
            pin,
            this->wom_initial_high_ ? 1 : 0,
            this->wom_blanking_time_,
            this->accel_range_);
        if (ok) {
            ESP_LOGI(TAG, "WoM enabled: threshold=%umg pin=INT%u blanking=%u",
                     this->wom_threshold_, this->wom_pin_num_, this->wom_blanking_time_);
        } else {
            ESP_LOGE(TAG, "WoM configuration failed");
        }
        return;  // skip polling-mode setup
    }

    qmi8658.configAccelerometer(
        this->accel_range_,
        this->accel_odr_,
        this->accel_lpf_mode_);
    qmi8658.configGyroscope(
        this->gyro_range_,
        this->gyro_odr_,
        this->gyro_lpf_mode_);

    if (this->interrupt_pin_1_ != nullptr)  // Don't seem to work very well? Use interrupt 2
    {
        this->interrupt_pin_1_->setup();
        qmi8658.enableINT(SensorQMI8658::IntPin::INTERRUPT_PIN_1);
        qmi8658.enableDataReadyINT();
        ESP_LOGI(TAG, "Interrupt 1 enabled");
    }
    if (this->interrupt_pin_2_ != nullptr)
    {
        this->interrupt_pin_2_->setup();
        qmi8658.enableINT(SensorQMI8658::IntPin::INTERRUPT_PIN_2);
        qmi8658.enableDataReadyINT();
        ESP_LOGI(TAG, "Interrupt 2 enabled");
    }

    if (this->accel_x_sensor_ != nullptr || this->accel_y_sensor_ != nullptr || this->accel_z_sensor_ != nullptr)
    {
        ESP_LOGI(TAG, "Enabling Accelerometer");
        qmi8658.enableAccelerometer();
    }

    if (this->gyro_x_sensor_ != nullptr || this->gyro_y_sensor_ != nullptr || this->gyro_z_sensor_ != nullptr)
    {
        ESP_LOGI(TAG, "Enabling Gyroscope");
        qmi8658.enableGyroscope();
    }
}

void QMI8658Component::dump_config() {
    ESP_LOGCONFIG(TAG, "QMI8658:");
    LOG_I2C_DEVICE(this);
    if (this->is_failed()) {
        ESP_LOGE(TAG, "Communication with QMI8658 failed!");
    }
    LOG_UPDATE_INTERVAL(this);
    LOG_PIN("  Interrupt pin 1: ", this->interrupt_pin_1_);
    LOG_PIN("  Interrupt pin 2: ", this->interrupt_pin_2_);
    LOG_SENSOR("  ", "Acceleration X", this->accel_x_sensor_);
    LOG_SENSOR("  ", "Acceleration Y", this->accel_y_sensor_);
    LOG_SENSOR("  ", "Acceleration Z", this->accel_z_sensor_);
    LOG_SENSOR("  ", "Gyro X", this->gyro_x_sensor_);
    LOG_SENSOR("  ", "Gyro Y", this->gyro_y_sensor_);
    LOG_SENSOR("  ", "Gyro Z", this->gyro_z_sensor_);
    LOG_SENSOR("  ", "Temperature", this->temperature_sensor_);
}

void QMI8658Component::loop() {
    if (this->wom_enabled_) {
        // INT line is wired to a separate gpio binary_sensor — nothing to do here.
        return;
    }
    PollingComponent::loop();

    if (this->interrupt_pin_1_ != nullptr)
    {
        bool interrupt = this->interrupt_pin_1_->digital_read();
        if (interrupt)
            this->update();
    }
    if (this->interrupt_pin_2_ != nullptr)
    {
        bool interrupt = this->interrupt_pin_2_->digital_read();
        if (interrupt)
            this->update();
    }
}

void QMI8658Component::update() {
    if (this->wom_enabled_) return;  // no polling in WoM mode

    if (qmi8658.getDataReady()) {
        float temperature = qmi8658.getTemperature_C();
        ESP_LOGD(TAG, ">      %lu   %.2f ℃", qmi8658.getTimestamp(), temperature);
        if (this->temperature_sensor_ != nullptr)
            temperature_sensor_->publish_state(temperature);

        if (qmi8658.getAccelerometer(accel_data.x, accel_data.y, accel_data.z)) {
            ESP_LOGD(TAG, "ACCEL:  %f  %f  %f", accel_data.x, accel_data.y, accel_data.z);
            if (this->accel_x_sensor_ != nullptr)
                accel_x_sensor_->publish_state(accel_data.x);
            if (this->accel_y_sensor_ != nullptr)
                accel_y_sensor_->publish_state(accel_data.y);
            if (this->accel_z_sensor_ != nullptr)
                accel_z_sensor_->publish_state(accel_data.z);
        }

        if (qmi8658.getGyroscope(gyro_data.x, gyro_data.y, gyro_data.z)) {
            ESP_LOGD(TAG, "GYRO:  %f  %f  %f", gyro_data.x, gyro_data.y, gyro_data.z);
            if (this->gyro_x_sensor_ != nullptr)
                this->gyro_x_sensor_->publish_state(gyro_data.x);
            if (this->gyro_y_sensor_ != nullptr)
                this->gyro_y_sensor_->publish_state(gyro_data.y);
            if (this->gyro_z_sensor_ != nullptr)
                this->gyro_z_sensor_->publish_state(gyro_data.z);
        }
    }
    else{
        ESP_LOGE(TAG, "Data not ready");
    }
}

float QMI8658Component::get_setup_priority() const { return setup_priority::DATA; }

}  // namespace qmi8658
}  // namespace esphome
