import std;
fn invalid() -> u8[:] {
    var local: u8[>..] = [];
    local.append("expired");
    return local;
}
fn main() { print(invalid()); }
