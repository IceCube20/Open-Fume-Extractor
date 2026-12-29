static void check(bool result, const char* message) {
  if (!result) throw std::runtime_error(message);
}

static void reset(uint32_t now) {
  clock_ms = now;
  sent = 0;
  fw_update_active = false;
  status.update_active = false;
  discover_response_pending = false;
}

static void run() {
  Frame request;
  request.src = ADDR_MASTER;
  request.dst = ADDR_BROADCAST;
  request.cmd = CMD_DISCOVER_MODULES;
  request.seq = 77;
  request.len = 1;
  request.payload[0] = 229;
  reset(1000);
  for (unsigned i = 0; i < 10000; ++i) { poll_pending_discover_response(); ++clock_ms; }
  check(sent == 0, "unsolicited discovery transmission");
  for (unsigned fast = 0; fast < 2; ++fast) {
    request.len = fast ? 2 : 1;
    request.payload[1] = UID_DISCOVERY_JOIN_WINDOW_MS;
    for (unsigned round = 0; round < 256; ++round) {
      request.payload[0] = uint8_t(round);
      const auto gap = discover_delay_ms(request);
      check(gap >= 5 && gap <= (fast ? 50U : 383U), "response exceeds reserved slot");
    }
    reset(1000);
    schedule_test(request);
    check(discover_response_pending && discover_response_started_ms == 1000, "grant not scheduled");
    clock_ms = discover_response_due_ms - 1;
    poll_pending_discover_response();
    check(sent == 0 && discover_response_pending, "discovery replied before slot");
    ++clock_ms;
    poll_pending_discover_response();
    check(sent == 1 && !discover_response_pending, "solicited discovery lost");
    poll_pending_discover_response();
    check(sent == 1, "solicited reply sent twice");
  }
  reset(1000);
  schedule_test(request);
  clock_ms = 1421;
  poll_pending_discover_response();
  check(sent == 0 && !discover_response_pending, "expired discovery reply escaped into normal traffic");
  reset(0xffffff00U);
  schedule_test(request);
  clock_ms += 421;
  poll_pending_discover_response();
  check(sent == 0 && !discover_response_pending, "stale discovery survived millis wrap");
  reset(1000);
  schedule_test(request);
  clock_ms = discover_response_due_ms;
  fw_update_active = true;
  poll_pending_discover_response();
  check(sent == 0 && !discover_response_pending, "discovery reply sent during OTA");
  schedule_test(request);
  check(!discover_response_pending, "OTA accepted new discovery request");
  if (is_display) {
    fw_update_active = false;
    status.update_active = true;
    schedule_test(request);
    check(!discover_response_pending, "display update accepted discovery request");
  }
}
