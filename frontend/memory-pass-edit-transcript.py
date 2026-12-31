import pathlib,subprocess,sys,shutil
root=pathlib.Path('/home/toby/dev/ftlc-goose')
p=root/'prepare_frontend.py'
s=p.read_text()
needle="(work / 'goose_frontend.cpp').write_text(src)"
assert s.count(needle)==1
insert='''
# Native embedding adapters: upstream checker/generator semantics stay intact.
hook = """namespace goose {
static SourceProvider embedded_source_provider;
static string *embedded_c_output = nullptr;
void ConfigureEmbedded(SourceProvider provider,string *output) {
    embedded_source_provider=std::move(provider); embedded_c_output=output;
}
}\n"""
anchor='namespace goose {\\n'
assert src.count(anchor) >= 1
src=src.replace(anchor,hook+anchor,1)
parse='ParseProgram(ast, filename, stdlibdirs, DirOf(exe));'
assert src.count(parse)==1
src=src.replace(parse,'ParseProgram(ast, filename, stdlibdirs, DirOf(exe), embedded_source_provider);')
write='if (!WriteFileMakingDirs(outfile, out))'
assert src.count(write)==1
src=src.replace(write,'if (embedded_c_output) embedded_c_output->swap(out);\\n            else '+write)
stats='(int)out.size());'
assert src.count(stats)==1
src=src.replace(stats,'(int)(embedded_c_output ? embedded_c_output->size() : out.size()));')
'''
s=s.replace(needle,insert+'\n'+needle)
p.write_text(s)
shutil.copyfile('/tmp/ftlc_goose_memory_driver.cpp',root/'driver.cpp')
# Save the adapter and prepare script under the project before executing them.
shutil.copyfile(__file__,root/'memory-pass-recipe.py')
for recipe in ['prepare_frontend.py','prepare_driver.py']:
    print(recipe,flush=True)
    result=subprocess.run([sys.executable,str(root/recipe)])
    if result.returncode:sys.exit(result.returncode)
