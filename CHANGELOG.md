# Changelog for ugv_sdk

## 0.8.1 (Sakar Robotics fork, unreleased)
-------------------
* Fixed `AsyncCAN` and `AsyncSerial` aborting the process when an I/O error
  closed the port: `Close()` ran on the I/O thread and joined that thread from
  itself (`std::system_error`, "Resource deadlock avoided"). It now only stops
  the I/O thread there; `Open()` or the destructor joins it.
* `Open()` can be called again after an I/O error closed the port.
* `AsyncCAN` closes its socket once, through the stream that owns it, and
  initialises `can_fd_` to -1 (a never-opened port used to close an arbitrary
  descriptor in its destructor).
* Read and write errors are logged to `stderr` before the port closes.
* Added `utest_async_port_close` (pseudo-terminal hang-up for serial, vcan
  interface down/up for CAN).

## 0.1.5 (2020-06-17)
-------------------
* Merged multiple small libraries into one "wrp_sdk"
* Changed to "plain" project structure
* Contributors: Ruixiang Du

## 0.1.4 (2020-04-01)
-------------------
* Added initial support of Hunter
* Contributors: Ruixiang Du

## 0.1.3 (2019-09-15)
------------------
* Unified implementation of UART/CAN for firmware and SDK
* Improvements of code organization
* Contributors: Ruixiang Du

## 0.1.2 (2019-08-02)
------------------
* Added full UART support
* Contributors: Ruixiang Du

## 0.1.1 (2019-06-14)
------------------
* Deprecated initial serial interface support (new one under development)
* Added full CAN support
* Improved multi-threading implementation
* Contributors: Ruixiang Du
  
## 0.1.0 (2019-05-07)
------------------

* Added basic serial communication support 
* Provided C++ interface, ROS/LCM demo
* Contributors: Ruixiang Du
