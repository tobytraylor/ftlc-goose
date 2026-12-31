import std;
import text from "/home/toby/dev/gandr/packages/runtime/tasks/third_party/goose_text";
import argparse from "/home/toby/dev/gandr/packages/cli/third_party/goose_argparse";
import watch from "/home/toby/dev/gandr/packages/cli/third_party/goose_watch";
import terminal from "/home/toby/dev/gandr/packages/cli/third_party/goose_terminal";
import output from "/home/toby/dev/gandr/packages/cli/output";
import prompts from "/home/toby/dev/gandr/extensions/prompts";
import common from "/home/toby/dev/gandr/packages/compiler";
import gandr from "/home/toby/dev/gandr/packages/cli";
fn main() { var out: u8[>..] = []; json_text(out, "okay"); print(out); }
