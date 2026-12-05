#include "TaskHealthDiagnostics.h"
#include <cassert>
#include <cstring>
#include <cstdio>
unsigned locked = 0;
TaskStatus_t current;
void enterCritical(int*) { assert(!locked); ++locked; }
void exitCritical(int*) { assert(locked == 1); --locked; }
void vTaskGetInfo(TaskHandle_t task, TaskStatus_t* out, BaseType_t scan, eTaskState) {
  assert(!locked && !task && scan == pdFALSE); *out = current;
}
void registerFromOtherTranslationUnit();
int main() {
  char sourceName[] = "usb_storage";
  current.xHandle = reinterpret_cast<void*>(7); current.xTaskNumber = 99; current.pcTaskName = sourceName;
  registerFromOtherTranslationUnit();
  memset(sourceName, '?', sizeof(sourceName) - 1);
  char label[ofe_task_health::NAME_BYTES];
  assert(ofe_task_health::registeredName(7, 99, label) && !strcmp(label, "usb_storage"));
  assert(!ofe_task_health::registeredName(7, 100, label));
  current.xTaskNumber = 100; current.pcTaskName = "replacement";
  ofe_task_health::registerCurrent();
  assert(ofe_task_health::registeredName(7, 100, label) && !strcmp(label, "replacement"));
  assert(!ofe_task_health::registeredName(7, 99, label));
  puts("PASS: task-name registry is shared across translation units, owns copied labels and rejects reused identity");
}
