#define USB_MULTI_DRIVE_TEST
#include "test_transfer.cpp"

void selectSd() {
  assert(selectDrive(state->generation, SD_DRIVE, drives[SD_DRIVE].instance));
  pump();
  assert(ready && present && selectedDrive == SD_DRIVE && !device && !vfs);
  assert(!strcmp(filesystemRoot(), "/sd"));
}
int main() {
  reset(false);
  ofe_sd::testAvailable = true;
  pump();
  assert(ready && present && selectedDrive == SD_DRIVE && detected());
  assert(!device && !vfs && !installCalls);
  assert(drives[SD_DRIVE].instance && !drives[SD_DRIVE].handle);
  const char* reason = nullptr;
  assert(!selectDrive(state->generation - 1, SD_DRIVE, drives[SD_DRIVE].instance, &reason));
  assert(!strcmp(reason, "STALE"));
  assert(!selectDrive(state->generation, SD_DRIVE, drives[SD_DRIVE].instance + 1, &reason));
  assert(!strcmp(reason, "CHANGED"));
  auto json = statusJson(false);
  assert(json.find("\"kind\":\"sd\"") != std::string::npos);
  assert(json.find("\"volume_name\":\"SD TEST\"") != std::string::npos);
  assert(json.find("\"drive_limit\":4") != std::string::npos);
  const auto token = upload("sd.bin", 40000);
  assert(!selectDrive(state->generation, SD_DRIVE, drives[SD_DRIVE].instance, &reason));
  assert(!strcmp(reason, "BUSY"));
  const auto checks = ofe_sd::testChecks;
  clockValue += 20000; pump();
  assert(ofe_sd::testChecks == checks && state->token == token);
  writeAll(token, 40000); commit(token);
  assert(disk.at("/sd/sd.bin").bytes.size() == 40000);
  assert(!disk.count("/usb/sd.bin"));
  const auto readToken = openRead("sd.bin");
  WebServer server; server.response.expected = &disk.at("/sd/sd.bin").bytes;
  assert(sendFile(server, readToken)); pump(); clean();
  assert(server.response.received == 40000);
  puts("PASS: SD-only detection, metadata, streamed write/read and no health probe during transfer");

  connect(1); pump();
  const auto usbInstance = drives[0].instance;
  const auto sdInstance = drives[SD_DRIVE].instance;
  const auto oldGeneration = state->generation;
  assert(selectDrive(oldGeneration, 0, usbInstance)); pump();
  assert(ready && device && selectedDrive == 0);
  assert(!receiveBegin("stale.bin", 1, oldGeneration, 0));
  auto usbToken = upload("usb.bin", 3); writeAll(usbToken, 3); commit(usbToken);
  assert(disk.count("/usb/usb.bin") && disk.count("/sd/sd.bin"));
  selectSd();
  assert(disk.count("/sd/sd.bin") && !disk.count("/sd/usb.bin"));
  assert(matchesDrive(SD_DRIVE, sdInstance) && !matchesDrive(0, usbInstance));
  assert(command("eject", state->generation, 0)); pump();
  assert(!ready && sdEjected && !ofe_sd::testMounted);
  const auto mounts = ofe_sd::testMounts;
  clockValue += 30000; pump();
  assert(ofe_sd::testMounts == mounts && !ready);
  selectSd(); assert(ofe_sd::testMounts == mounts + 1);
  ofe_sd::testUnmountFails = true;
  assert(command("eject", state->generation, 0)); pump();
  assert(!ready && !sdEjected && state->phase == Phase::Error);
  assert(!strcmp(state->message, "SD unmount failed; do not remove card"));
  ofe_sd::testUnmountFails = false; selectSd();
  puts("PASS: isolated USB/SD paths, stale generation rejection and SD eject/remount");

  ofe_sd::testAvailable = false; clockValue += 1001; pump();
  assert(!ready && !present && selectedDrive == NO_DRIVE && !drives[SD_DRIVE].connected);
  assert(drives[0].connected && detected());
  assert(!matchesDrive(SD_DRIVE, sdInstance));
  ofe_sd::testAvailable = true; clockValue += 10001; pump();
  assert(drives[SD_DRIVE].connected && drives[SD_DRIVE].instance != sdInstance);
  assert(!ready && selectedDrive == NO_DRIVE);
  assert(!selectDrive(state->generation, SD_DRIVE, sdInstance));
  selectSd();
  clean(); resetMsc();
  puts("PASS: SD removal invalidates selection/identity, USB survives and replacement never silently falls back");

  reset(false); ofe_sd::testAvailable = true; pump();
  workerContext = true; unmount(); workerContext = false;
  selectedDrive = NO_DRIVE; present = false; autoSelectDrive = true;
  duringInfo = [](auto) {
    assert(selectDrive(state->generation, SD_DRIVE, drives[SD_DRIVE].instance));
  };
  connect(1); pump();
  assert(ready && selectedDrive == SD_DRIVE && !device);
  clean(); resetMsc();
  puts("PASS: automatic USB activation cannot replace an accepted SD selection");

  reset(); ofe_sd::testAvailable = true; clockValue += 10001; pump(); selectSd();
  ofe_sd::duringCheck = [] {
    assert(selectDrive(state->generation, 0, drives[0].instance));
    ofe_sd::testAvailable = false;
  };
  clockValue += 1001; pump();
  assert(ready && selectedDrive == 0 && device && !drives[SD_DRIVE].connected);
  clean(); resetMsc();
  puts("PASS: SD health failure preserves a switch accepted during the probe");

  reset(false); ofe_sd::testAvailable = true; pump();
  const auto originalCard = drives[SD_DRIVE].instance;
  assert(command("eject", state->generation, 0)); pump();
  ofe_sd::testSerial = "sd-87654321";
  assert(selectDrive(state->generation, SD_DRIVE, originalCard)); pump();
  assert(!ready && selectedDrive == NO_DRIVE && state->phase == Phase::Error);
  assert(drives[SD_DRIVE].instance != originalCard);
  assert(!selectDrive(state->generation, SD_DRIVE, originalCard));
  selectSd(); assert(!strcmp(drives[SD_DRIVE].serial, "sd-87654321"));
  clean(); resetMsc();
  puts("PASS: replacement after ejection renews identity and requires explicit reselection");
}
