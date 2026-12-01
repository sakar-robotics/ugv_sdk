/*
 * utest_async_port_close.cpp
 *
 * Copyright (c) 2026 Sakar Robotics
 *
 * Description: an I/O error closes an async port from its own I/O thread.
 *  Close() used to join that thread from itself, which throws EDEADLK
 *  ("Resource deadlock avoided"); the exception escaped the handler and
 *  aborted the process. These tests make a port fail under a running I/O
 *  thread and check that the process survives, the port reports closed, and
 *  (for CAN) that it opens again once the interface is back.
 *
 *  The CAN test needs a vcan interface it may take down and up: run it with
 *  UGV_SDK_TEST_VCAN=<interface name> as a user with CAP_NET_ADMIN and the
 *  vcan kernel module loaded. Without that variable it is skipped.
 */

#include <pty.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <thread>

#include "gtest/gtest.h"

#include "ugv_sdk/details/async_port/async_can.hpp"
#include "ugv_sdk/details/async_port/async_serial.hpp"

using westonrobot::AsyncCAN;
using westonrobot::AsyncSerial;

namespace {
// How long the I/O thread gets to notice the error and close the port.
constexpr std::chrono::milliseconds kCloseTimeout{2000};
constexpr std::chrono::milliseconds kPollPeriod{10};

const char *const kVcanEnvVar = "UGV_SDK_TEST_VCAN";

// Polls pred until it holds or kCloseTimeout runs out.
template <typename Predicate>
bool WaitFor(Predicate pred) {
  const auto deadline = std::chrono::steady_clock::now() + kCloseTimeout;
  while (std::chrono::steady_clock::now() < deadline) {
    if (pred()) return true;
    std::this_thread::sleep_for(kPollPeriod);
  }
  return pred();
}

// Runs an `ip link` command on the test interface; true on exit status 0.
bool IpLink(const std::string &args) {
  const std::string cmd = "ip link " + args;
  return std::system(cmd.c_str()) == 0;
}
}  // namespace

TEST(AsyncSerialClose, HangUpClosesPortWithoutAborting) {
  int master_fd = -1;
  int slave_fd = -1;
  char slave_name[128] = {0};
  ASSERT_EQ(openpty(&master_fd, &slave_fd, slave_name, nullptr, nullptr), 0)
      << "openpty failed: " << std::strerror(errno);
  // AsyncSerial opens the slave side by name; it keeps the pty alive itself.
  ::close(slave_fd);

  auto serial = std::make_shared<AsyncSerial>(slave_name);
  ASSERT_TRUE(serial->Open()) << "could not open " << slave_name;
  ASSERT_TRUE(serial->IsOpened());

  // Closing the master hangs the pty up: the pending read on the slave fails
  // with EIO on the I/O thread, which closes the port from that thread.
  ::close(master_fd);

  EXPECT_TRUE(WaitFor([&serial]() { return !serial->IsOpened(); }))
      << "the port did not report closed after the hang-up";
  // Leaving scope runs ~AsyncSerial on this thread, which joins the I/O thread.
}

TEST(AsyncCANClose, InterfaceDownClosesPortAndReopens) {
  const char *iface = std::getenv(kVcanEnvVar);
  if (iface == nullptr || iface[0] == '\0') {
    GTEST_SKIP() << "set " << kVcanEnvVar
                 << "=<vcan interface> (needs CAP_NET_ADMIN and the vcan "
                    "module) to run this test";
  }
  const std::string name(iface);

  // Start from a fresh interface; it may not exist yet, so ignore the delete.
  IpLink("delete dev " + name + " 2>/dev/null");
  ASSERT_TRUE(IpLink("add dev " + name + " type vcan"))
      << "could not create " << name;
  ASSERT_TRUE(IpLink("set " + name + " up"));

  auto can = std::make_shared<AsyncCAN>(name);
  ASSERT_TRUE(can->Open()) << "could not open " << name;
  ASSERT_TRUE(can->IsOpened());

  // Taking the interface down fails the pending read with ENETDOWN on the I/O
  // thread: the same thing a CAN link restart does to a robot's driver.
  ASSERT_TRUE(IpLink("set " + name + " down"));
  EXPECT_TRUE(WaitFor([&can]() { return !can->IsOpened(); }))
      << "the port did not report closed after the interface went down";

  // Once the link is back, the same object opens again: Open() joins the I/O
  // thread the read error left behind before starting a new one.
  ASSERT_TRUE(IpLink("set " + name + " up"));
  EXPECT_TRUE(can->Open()) << "could not reopen " << name;
  EXPECT_TRUE(can->IsOpened());

  can->Close();
  EXPECT_FALSE(can->IsOpened());
  IpLink("delete dev " + name);
}
