// Generated component runtime bindings; application logic stays in Goose.
import std;
import app_model;
namespace av=app_model;
extern fn host_text(id: i32, text: const u8[:]);
extern fn host_attribute(id: i32, name: const u8[:], value: const u8[:]);
extern fn host_class(id: i32, name: const u8[:], value: bool);
extern fn host_property(id: i32, name: const u8[:], value: bool);
extern fn host_remove();
extern fn host_schedule_flush();
var image: app_model::State[1] = [app_model::State {}];
var resumed = false;
var pending_writes = app_model::Writes {};
extern fn host_copy_frame_v1(destination:u8[:]) -> i64;
fn restore_state_frame(image:app_model::State[1]&) -> bool {
    var state_frame:u8[>..]=[];
    state_frame.resize(bytes_of(image).len + 10, 0);
    let size=host_copy_frame_v1(state_frame);
    if size<=0 || size>state_frame.len { return false; }
    let loaded,ok=from_bytes<app_model::State[>..]>(state_frame[..size]);
    if !ok || loaded.len!=1 || !app_model::valid(loaded[0]) { return false; }
    image[0]=loaded[0]; return true;
}
export fn resume() -> bool {
    if resumed || !restore_state_frame(image) { return false; }
    resumed = true; run_effects(0); return true;
}
export fn event(id: i32) -> u64 {
    if !resumed || image[0].active == 0 { return 0; }
    if id < 0 { return 0; }
    let staged = app_model::stage(image[0], pending_writes, id, flush_turn);
    if pending_writes.mask != 0 { host_schedule_flush(); }
    return staged;
}
export fn event_checked(id: i32, checked: i32) -> u64 {
    if !resumed || image[0].active == 0 || checked < 0 || checked > 1 { return 0; }
    let staged = app_model::stage(image[0], pending_writes, id, 0, checked, flush_turn);
    if pending_writes.mask != 0 { host_schedule_flush(); } return staged;
}
export fn flush() -> u64 { if !resumed || image[0].active == 0 { return 0; } return flush_turn(image[0], pending_writes); }
export fn pending() -> u64 { return pending_writes.mask; }
fn flush_turn(state: app_model::State&, writes: app_model::Writes&) -> u64 {
    let dirty = app_model::commit(state, writes); let leaf_dirty = writes.leaf_dirty; writes.leaf_dirty = 0;
    publish(dirty, leaf_dirty); return dirty;
}
fn publish(dirty: u64, leaf_dirty: u64 = 0) {
    let s: const app_model::State& = image[0];
    var text: u8[>..] = [];
    if (true) && (((dirty & 2) != 0) || ((dirty & 0) != 0 && (leaf_dirty & 0) != 0)) {
        text.clear(); format(text, s.v1);
        host_text(0, text);
    }
    run_effects(dirty);
}
fn run_effects(dirty: u64) {
    if !resumed || image[0].active == 0 { return; }
    let s: const app_model::State& = image[0];
}
export fn read(index: i32) -> i64 { return app_model::read(image[0], index); }
export fn read_latest(index: i32) -> i64 { let preview = app_model::project(image[0], pending_writes); return app_model::read(preview, index); }
export fn snapshot_size() -> i64 { return to_bytes(image).len; }
export fn dispose() { if resumed && image[0].active == 1 { image[0].active = 0; pending_writes.mask = 0; host_remove(); } }
fn main() {}
