#include "imu_vendor.h"
#include "gyro_qmi8658.h"   // vendor driver
#include "i2c_manager.h"    // unified I2C manager

// Local config and state
static ImuCfg g_cfg;
static float fx=0, fy=0, fz=1;   // filtered values
static i2c_manager::DeviceHandle g_imu_device = i2c_manager::IMU_DEVICE_HIGH; // will auto-detect

// rotate/flip by multiples of 90°
static void apply_orientation(float& gx, float& gy) {
    float rx=gx, ry=gy;
    switch(g_cfg.rot_deg) {
      case 0:   rx=gx;  ry=gy;  break;
      case 90:  rx= gy; ry=-gx; break;
      case 180: rx=-gx; ry=-gy; break;
      case 270: rx=-gy; ry= gx; break;
    }
    gx = g_cfg.flip_x * rx;
    gy = g_cfg.flip_y * ry;
}

bool imu_begin(const ImuCfg& cfg) {
    g_cfg = cfg;
    QMI8658_Init();  // returns void

    // simple bus check with auto-address detection (REVISION_ID is safer)
    // Try 0x6B first as it's the working address for this hardware
    uint8_t ping = 0;
    if (i2c_manager::readByte(i2c_manager::IMU_DEVICE_LOW, QMI8658_REVISION_ID, ping)) {
        g_imu_device = i2c_manager::IMU_DEVICE_LOW; // 0x6B
        Serial.println("[IMU] init OK (addr 0x6B)");
    } else if (i2c_manager::readByte(i2c_manager::IMU_DEVICE_HIGH, QMI8658_REVISION_ID, ping)) {
        g_imu_device = i2c_manager::IMU_DEVICE_HIGH; // 0x6A
        Serial.println("[IMU] init OK (addr 0x6A)");
    } else {
        Serial.println("[IMU] init failed (I2C read)");
        return false;
    }
    return true;
}

bool imu_read(float& ax, float& ay, float& az) {
    uint8_t buf[6];

    // Use i2c_manager with built-in retry logic
    if (!i2c_manager::read(g_imu_device, QMI8658_AX_L, buf, 6)) {
        return false;
    }

    int16_t rx = (int16_t)((buf[1]<<8)|buf[0]);
    int16_t ry = (int16_t)((buf[3]<<8)|buf[2]);
    int16_t rz = (int16_t)((buf[5]<<8)|buf[4]);
    ax = (float)rx / g_cfg.lsb_per_g;
    ay = (float)ry / g_cfg.lsb_per_g;
    az = (float)rz / g_cfg.lsb_per_g;

    // simple LPF smoothing
    const float A=0.12f;
    fx = fx*(1-A)+ax*A;
    fy = fy*(1-A)+ay*A;
    fz = fz*(1-A)+az*A;

    ax=fx; ay=fy; az=fz;
    return true;
}

bool imu_read_screen(int& px, int& py, int cx, int cy, int radius) {
    float ax=0, ay=0, az=1;
    if (!imu_read(ax,ay,az)) return false;

    // orientation
    float gx=ax, gy=ay;
    apply_orientation(gx,gy);

    // map to pitch/roll (sin ensures near-full travel)
    float pitch = atan2f(-gx, sqrtf(gy*gy + fz*fz));
    float roll  = atan2f( gy, fz );
    float sx = sinf(roll);
    float sy = sinf(pitch);

    int tx = cx + (int)(sx * (radius-4));
    int ty = cy + (int)(sy * (radius-4));

    px = tx; py = ty;
    return true;
}
