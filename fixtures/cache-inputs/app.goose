import std;
import os;
import tuning from "./tuning";
extern fn native_bias() -> i64;
export recursive fn stable(n: i64) -> i64 {
    if n < 2 { return n; }
    return stable(n - 1) + stable(n - 2);
}
fn main() {
    let argv = args(); assert(argv.len == 2);
    let n, ok = parse_int(argv[1]); assert(ok && n > 0 && n < 20);
    print("stable=", stable(n), " adjusted=", tuning::adjusted(n), " native=", native_bias());
}
