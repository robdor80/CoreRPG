"""Generate private diagnostic TUs from the unchanged, pinned probe. Run at repo root."""
from pathlib import Path
import sys
out = Path(sys.argv[1])
bank = Path("benchmarks/psychology/benchmark.cpp").read_text()
lines = bank.splitlines(True)
def part(a,b):
    return ''.join(lines[a-1:b])
assert 'initiative_catalog' in part(1215,1215)
# Reuse the actual policy declarations without constructing a campaign first.
setup = '''if (auto opt=getenv("ISOLATE")) {
    std::string_view mode(opt);
    std::ifstream config("policy.txt");
    U first;
    check(bool(config>>first));
''' + part(1021,1030) + '}\n' + part(1078,1091) + '''
    check(bool(config>>position.action));
''' + part(1095,1133) + part(1138,1139) + part(1141,1190) + part(1196,1209) + part(1214,1215) + '''
#include "isolated.hpp"
}
'''
bank=bank.replace('const auto v7 = base(n,','const auto v7 = getenv("ISOLATE") ? Bytes{} : base(n,')
bank=bank.replace(part(612,612),'if(!getenv("ISOLATE")) '+part(612,612))
bank=bank.replace(part(1078,1079),'std::array<U,10001> actions{}; size_t positions=0; actions[positions++]=first;\n'+part(1078,1079))
bank=bank.replace(part(1094,1094),part(1094,1094)+'actions.at(positions++)=position.action;\n')
bank=bank.replace(part(705,705),setup+part(705,705))
bank=bank.replace('void *operator new(', '#include "trace.hpp"\nvoid *operator new(')
bank=bank.replace('if (auto p = std::malloc(n ? n : 1))\n        return p;', '''if (auto p = std::malloc(n ? n : 1)) {
    live_bytes+=malloc_usable_size(p);
    high_bytes=std::max(live_bytes,high_bytes);
    return p;
}''').replace('std::free(p);','live_bytes-=malloc_usable_size(p); std::free(p);')
bank=bank.replace(part(724,724),'mark(phase);\n'+part(724,724)+'mark("end");\n')
bank=bank.replace('audit_active(0, "before");','audit_active(0, "before"); tracing=true; mark("frontier",image.size(),image.capacity());')
for key,v in [('c.enable_adaptation','17'),('BondRoot::activate','18')]:
    target='const auto status = '+key
    bank=bank.replace(target,f'mark("source{v}",source.size(),source.capacity()); dump("{v}.bin",source); '+target)
bank=bank.replace('const auto digest = HistoryPersistence::hash(image);','''dump("19.bin",image); mark("archive",image.size(),image.capacity());
    { auto temp=*seal; seal_fixture(temp,true); }
    const auto digest = HistoryPersistence::hash(image);''')
bank=bank.replace('audit_active(0, "after");','audit_active(0, "after"); mark("stable"); tracing=false; {std::ofstream config("policy.txt"); for(size_t j=0;j<positions;j++) config<<actions[j]<<" ";} check(image==read_image("19.bin") && snapshot.serialize()==image);')
(out/'driver.cpp').write_text(bank)
for tu,marks in {
 'psychology_persistence':[
 ('auto b = std::make_shared<Block>();','decoded'),
 ('    rebuild_activities(*b);','activities'),
 ('    // Replay is complete.' if 'void Root::verify_bond_image' in Path('src/psychology_persistence.cpp').read_text() else '    b->receipts.assign_sorted','receipts'),
 ('    b->append_to(scratch, data);','block_check'),
 ('    rebuild_organization(*b);','organization'),
 ('    if (seal) verify_bonds();','rebuilt'),
 ('    auto archive = [&]','encode'),
 ('        const auto save_crc =','frame'),
 ('        copy.root.reset();','reset18'),
 ('        const auto result = restore_adaptation','released18')],
 'bond_campaign':[
 ('    return HistoryPersistence::hash(buf);','identity'),
 ('        require(std::ranges::equal(original','check18'),
 ('        auto& root = *c.root;', 'checked18'),
 ('        c.root.reset();','reset19'),
 ('        status = restore_bonds(dest','released19'),
 ('        require(std::ranges::equal(copy','check19'),
 ('        r.verify_bond_image(*b, image);','check19'),
 ('        dest.root.swap(copy.root);','publish19')]
}.items():
    source=Path('src',tu+'.cpp').read_text()
    for key,label in marks:
        if key not in source: continue
        call='phase_mark("frame",frame.size(),frame.capacity());' if label=='frame' else 'phase_mark("identity",buf.size(),buf.capacity());' if label=='identity' else f'phase_mark("{label}",0,0);'
        if label=='receipts':
            call = """{
                size_t used=0,cap=0;
                b->memories.journals.each([&](auto,const auto& j){
                    used+=j->size()*sizeof(Episode); cap+=j->capacity()*sizeof(Episode);
                });
                phase_mark("journals",used,cap);
            }""" + call
        source=source.replace(key,call+'\n'+key)
    (out/(tu+'.cpp')).write_text('#include <cstddef>\nvoid phase_mark(const char*,std::size_t,std::size_t);\n'+source)
