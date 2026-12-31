import std;
import text from "/home/toby/dev/gandr/packages/runtime/tasks/third_party/goose_text";
import argparse from "/home/toby/dev/gandr/packages/cli/third_party/goose_argparse";
import watch from "/home/toby/dev/gandr/packages/cli/third_party/goose_watch";
import terminal from "/home/toby/dev/gandr/packages/cli/third_party/goose_terminal";
import output from "/home/toby/dev/gandr/packages/cli/output";
import prompts from "/home/toby/dev/gandr/extensions/prompts";
import common from "/home/toby/dev/gandr/packages/compiler";
import gandr from "/home/toby/dev/gandr/packages/cli";

// Research adapter: actual CLI cache/staging helpers, native stages only.
// No browser compiler invocation, CLI configuration parser, or asset publication.
fn main() {
    let root = required_env("GANDR_BENCH_ROOT");
    let repo = required_env("GANDR_REPO_ROOT");
    let gsxc = required_env("GANDR_GSXC");
    let goose = required_env("GANDR_GOOSE");
    let wasm = required_env("GANDR_WASM");
    let native_std = required_env("GANDR_NATIVE_STDLIB");
    let wasm_std = required_env("GANDR_WASM_STDLIB");
    let cc = required_env("GANDR_CC");
    let entry = str(root, "/src/App.gsx");
    let out = str(root, "/build/gandr");
    let generated = str(out, "/generated");
    let framework = str(out, "/framework");
    let cache = str(out, "/cache");
    let config_dir = str(framework, "/config");
    ensure_dir(generated); ensure_dir(config_dir); ensure_dir(cache);
    let model = str(generated, "/app_model.goose");
    let client = str(generated, "/client.goose");
    let manifest = str(generated, "/manifest.json");
    let snapshot = compile_input_snapshot(root, repo, manifest, gsxc, goose, wasm, native_std, wasm_std, cc);
    var key = input_key(root, entry, manifest, repo, gsxc, goose, wasm, native_std, wasm_std, cc);
    let gsx_outputs = str(model, "\n", client, "\n", manifest);
    let gsx_marker = str(cache, "/gsx");
    let gsx_reason = cache_reason(gsx_marker, key, gsx_outputs);
    print("BENCH gsx ", gsx_reason);
    var command: u8[>..] = [];
    if gsx_reason != "cache-hit" {
        quoted(command, gsxc); command.push(' '); quoted(command, entry);
        command.append(" --out "); quoted(command, generated); command.append(" --namespace app_model");
        command_status(command);
        if compile_input_snapshot(root, repo, manifest, gsxc, goose, wasm, native_std, wasm_std, cc) != snapshot { fail("benchmark source changed during GSX build"); }
        var dependencies: u8[>..] = [];
        if !append_gsx_dependencies(dependencies, manifest) { fail("missing verified GSX dependencies"); }
        key = input_key(root, entry, manifest, repo, gsxc, goose, wasm, native_std, wasm_std, cc);
        publish_cache(gsx_marker, key, gsx_outputs);
    }
    if application_has_refs(manifest) { fail("native benchmark fixture unexpectedly requires browser refs"); }
    let source = str(repo, "/packages/server/application.goose");
    let transport = str(repo, "/packages/server/transport.c");
    let ports = str(repo, "/build/config/ports.goose");
    let canonical_build = str(repo, "/packages/server/application.build");
    var host_source: u8[>..] = [];
    if !read_file(source, host_source) { fail("cannot read host"); }
    var package_imports: u8[>..] = []; package_declarations(manifest, package_imports);
    var joined: u8[>..] = []; joined.append(package_imports); joined.append(host_source);
    let with_model = replace_all(joined, "import app_model;", "import app_model from \"../generated\";");
    let with_ports = replace_all(with_model, "import ports;", "import ports from \"./config\";");
    let application = str(framework, "/application.goose");
    if !write_changed(application, with_ports) { fail("cannot stage host"); }
    stage_file(transport, str(framework, "/transport.c"));
    stage_file(canonical_build, str(framework, "/application.build"));
    stage_file(ports, str(config_dir, "/ports.goose"));
    ensure_dir(str(framework, "/development"));
    stage_file(str(repo, "/packages/server/development/application_dev.goose"), str(framework, "/development/application_dev.goose"));
    stage_native_manifest(repo, framework);
    build_gzip_module(framework, out, goose, native_std, cc);
    let host_key = derived_key(key, "host-development", str(repo, "/packages/server/development/application_dev.goose"), str(framework, "/native"), str(framework, "/third_party/picohttpparser"), str(framework, "/native-files.txt"), "");
    let native_key = derived_key(host_key, "native", source, canonical_build, transport, ports, model);
    let native = str(out, "/native");
    let native_marker = str(cache, "/native");
    let native_reason = cache_reason(native_marker, native_key, native);
    print("BENCH native ", native_reason);
    if native_reason != "cache-hit" {
        command.clear(); quoted(command, goose); command.append(" build --offline --debug --stdlib "); quoted(command, native_std);
        command.append(" --cc "); quoted(command, cc); command.append(" -o "); quoted(command, native); command.push(' '); quoted(command, application);
        command_status(command);
        if input_key(root, entry, manifest, repo, gsxc, goose, wasm, native_std, wasm_std, cc) != key { fail("benchmark inputs changed during native build"); }
        publish_cache(native_marker, native_key, native);
    }
}
