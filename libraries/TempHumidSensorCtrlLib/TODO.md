# TempHumidSensorCtrlLib: open issues

Found 2026-10-23 while building `spikes/s3-climate-sensor`.

## 1. `open()` / `ioctl()` unchecked, path and address hardcoded

`src/TempController.cpp:23-25`

- **`open()` fails:** the first write reports "Bad file descriptor", which hides
  the real cause.
- **`ioctl(I2C_SLAVE)` fails with EBUSY** (a kernel driver owns 0x44; `i2cdetect`
  shows `UU`): the fd never gets an address, so writes go to **0x00, the
  general-call address**. *From memory of `drivers/i2c/i2c-dev.c`, not tested.*
- **Hardcoded `/dev/i2c-1`:** on the dev desktop that's an NVIDIA DDC bus the
  user can write to, so constructing the controller there pokes the GPU.
- Errors raised in the constructor reach nobody, because nothing can be
  connected yet.

Fix: move setup into an `Open()` that the caller invokes after connecting
signals, with the bus and address coming from config (`PLAN.md`:
`"climate": { "bus": ..., "address": ... }`).

```cpp
// TempController.h
bool Open(const QString& sDevice, quint8 nAddress);
bool IsOpen() const { return m_nI2C_FileDescriptor >= 0; }

// TempController.cpp
bool CTempController::Open(const QString& sDevice, quint8 nAddress)
{
    m_nI2C_FileDescriptor = ::open(sDevice.toLocal8Bit().constData(), O_RDWR);
    if (m_nI2C_FileDescriptor < 0)
    {
        const int nError = errno;   // capture before anything else can clobber it
        emit ErrorOccurred(QStringLiteral("open(%1) failed: %2")
                            .arg(sDevice, qt_error_string(nError)));
        return false;
    }

    if (::ioctl(m_nI2C_FileDescriptor, I2C_SLAVE, nAddress) < 0)
    {
        const int nError = errno;   // EBUSY = kernel driver owns the address
        ::close(m_nI2C_FileDescriptor);
        m_nI2C_FileDescriptor = -1;
        emit ErrorOccurred(QStringLiteral("ioctl(I2C_SLAVE) on %1 failed: %2")
                            .arg(sDevice, qt_error_string(nError)));
        return false;
    }
    return true;
}
```

Also: initialise `m_nI2C_FileDescriptor(-1)` in the constructor, guard
`StartSingleMeasurement()` with `IsOpen()`, and only `close()` a valid fd in
the destructor.

Caller:

```cpp
CTempController oSensor;
connect(&oSensor, &CTempController::ErrorOccurred, ...);
if (!oSensor.Open(QStringLiteral("/dev/i2c-1"), 0x44))
    return;
```

## 2. Minor

**`errno` without `<cerrno>`.** It only compiles because another header includes it.

```cpp
#include <cerrno>
```

**Getters return 0.0 before the first reading**, which looks like a real value.

```cpp
std::optional<double> GetTemperature() const;   // empty until the first good reading
```

(Or start the members at `qQNaN()` and let callers check with `qIsNaN()`.)
