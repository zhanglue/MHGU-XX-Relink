// Included by settings_panel.cpp inside its namespace, after the shared row
// helpers.
struct ControllerEditor {
  ControllerMap map = {};
  bool initialized = false, armed = false;
  int target = -1;
  int previous[CM_COUNT] = {0};
  Uint64 started = 0;
} controller_editor;
bool save();
const char *controller_names[CM_COUNT] = {"A (confirm)",
                                          "B (back)",
                                          "X",
                                          "Y",
                                          "L / L1",
                                          "R / R1",
                                          "ZL / L2",
                                          "ZR / R2",
                                          "Start",
                                          "Select",
                                          "D-pad up",
                                          "D-pad down",
                                          "D-pad left",
                                          "D-pad right",
                                          "L3",
                                          "R3",
                                          "Left stick X",
                                          "Left stick Y",
                                          "Right stick X",
                                          "Right stick Y"};
const char *controller_source_names[CM_COUNT] = {
    "b2", "b1", "b4", "b3", "b10", "b11", "a5", "a6", "b7", "b5", "b12", "b13", "b14", "b15", "b8", "b9", "a1", "a2", "a3", "a4"
};
bool controller_editor_recording() {
  return s.view == View::ControllerMap && controller_editor.target >= 0;
}
void controller_editor_cancel() {
  int target = controller_editor.target;
  controller_editor.target = -1;
  host_controller_capture(false);
  if (target >= 0) {
    s.focus = "device.control." + std::to_string(target);
    s.focus_request = false;
  }
}
void controller_editor_rows(std::vector<Row> &rows) {
  int raw[CM_COUNT];
  char guid[33];
  host_controller_raw(raw, guid);
  if (!*guid) {
    if (controller_editor.target >= 0)
      controller_editor_cancel();
    header(rows, "device.none", tr("No controller connected"));
    action(rows, "device.close", tr("Back"), [] { pop(); });
    return;
  }
  auto &e = controller_editor;
  if (!e.initialized || strcmp(e.map.guid, guid)) {
    host_controller_capture(false);
    e.target = -1;
    controller_map_identity(&e.map, guid);
    ControllerMap loaded;
    if (controller_map_parse(s.draft.controller_map, &loaded) &&
        !strcmp(loaded.guid, guid))
      e.map = loaded;
    e.initialized = true;
  }
  header(rows, "device.description",
         tr("A confirms / B returns in gameplay and Relink. Save to apply."));
  if (e.target >= 0) {
    header(rows, "device.prompt",
           fmt("Operate the physical control for: %s",
               tr(controller_names[e.target])));
    if (e.target >= CM_LX)
      header(rows, "device.direction",
             tr("Push right for X, down for Y; release the stick first."));
    if (SDL_GetTicks() - e.started > 15000)
      controller_editor_cancel();
    else if (!e.armed) {
      bool neutral = true;
      for (int i = 0; i < CM_COUNT; i++)
        if (abs(raw[i]) > 12000)
          neutral = false;
      if (neutral) {
        memcpy(e.previous, raw, sizeof raw);
        e.armed = true;
      }
    } else {
      for (int source = 0; source < CM_COUNT; source++) {
        int token = (source + 1) * (raw[source] < 0 ? -1 : 1);
        if (!controller_map_source_valid(e.target, token))
          continue;
        bool pressed =
            abs(raw[source]) > 20000 && abs(e.previous[source]) <= 12000;
        if (pressed && controller_map_bind(&e.map, e.target, token)) {
          controller_map_format(&e.map, s.draft.controller_map,
                                sizeof s.draft.controller_map);
          controller_editor_cancel();
          break;
        }
      }
      memcpy(e.previous, raw, sizeof raw);
    }
  }
  for (int i = 0; i < CM_COUNT; i++) {
    Row row;
    row.id = "device.control." + std::to_string(i);
    row.title = tr(controller_names[i]);
    int source = e.map.source[i];
    row.value = e.target == i ? tr("Waiting for input...")
                              : tr(controller_source_names[abs(source) - 1]);
    if (source < 0)
      row.value += " (-)";
    row.activate = [i] {
      controller_editor.target = i;
      controller_editor.armed = false;
      controller_editor.started = SDL_GetTicks();
      host_controller_capture(true);
    };
    rows.push_back(std::move(row));
  }
  if (e.target >= 0)
    action(rows, "device.cancel", tr("Cancel recording"),
           [] { controller_editor_cancel(); });
  else {
    action(rows, "device.reset", tr("Restore device defaults"), [] {
      char guid[33];
      int raw[CM_COUNT];
      host_controller_raw(raw, guid);
      controller_map_identity(&controller_editor.map, guid);
      controller_map_format(&controller_editor.map, s.draft.controller_map,
                            sizeof s.draft.controller_map);
    });
    action(rows, "device.save", tr("Save"), [] {
      if (save())
        pop();
    });
    action(rows, "device.close", tr("Back"), [] { pop(); });
  }
}
