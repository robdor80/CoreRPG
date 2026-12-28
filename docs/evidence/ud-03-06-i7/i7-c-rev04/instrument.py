"""Instrument copies in a separate build, without changing production allocation."""
from pathlib import Path
import sys
out = Path(sys.argv[1])
bank = Path("benchmarks/psychology/benchmark.cpp").read_text()
bank=bank.replace('void *operator new(', '#include "trace.hpp"\nvoid *operator new(')
bank=bank.replace('if (auto p = std::malloc(n ? n : 1))\n        return p;', '''if (auto p = std::malloc(n ? n : 1)) {
    live_bytes+=malloc_usable_size(p);
    high_bytes=std::max(live_bytes,high_bytes);
    return p;
}''').replace('std::free(p);','live_bytes-=malloc_usable_size(p); std::free(p);')
bank=bank.replace('        fn();','''        if (std::string_view(phase)=="i7_probe_enable18") tracing=true;
        if (tracing && std::string_view(phase)!="i6_advance64") mark(phase);
        fn();
        if (tracing && std::string_view(phase)!="i6_advance64") mark("end");
        if (std::string_view(phase)=="p42_verify_rollback") tracing=false;''')
bank=bank.replace('audit_active(0, "before");','audit_active(0, "before"); mark("frontier",image.size(),image.capacity());')
for key,v in [('c.enable_adaptation','17'),('BondRoot::activate','18')]:
    target='const auto status = '+key
    bank=bank.replace(target,f'mark("source{v}",source.size(),source.capacity()); print_digest("{v}",source); '+target)
bank=bank.replace('if (expanded) p42::trace(c, cases, case_start, "frontier", -1);',
                  'mark("trace_begin", cases.size()*sizeof(p42::Scenario), cases.capacity()*sizeof(p42::Scenario)); p42::trace(c, cases, case_start, "frontier", -1); mark("trace_end");')
bank=bank.replace('if (expanded) check(image == snapshot.serialize());',
                  'mark("live",image.size(),image.capacity()); { auto frozen=snapshot.serialize(); mark("both",frozen.size(),frozen.capacity()); check(image == frozen); }')
bank=bank.replace('image = Snapshot(snapshot).serialize_once(&image);', 'image = Snapshot(snapshot).serialize_once(&image); mark("frozen",image.size(),image.capacity());')
bank=bank.replace('if (expanded) p42::compare_archive(file.get(), image, archive);', 'mark("live",image.size(),image.capacity()); if (expanded) p42::compare_archive(file.get(), image, archive);')
bank=bank.replace('events += result.events;\n                effects', '''if (c.now()>=1000007 && c.now()<=1000014)
                    fprintf(stderr,"BATCH %lu %lu %lu %lu %lu %lu %u\\n", c.now(),c.last_agenda_id(),result.processed,result.decisions,result.effects,result.events,unsigned(result.status));
                events += result.events;
                effects''')
header=Path("benchmarks/psychology/p42_scenarios.hpp").read_text()
header=header.replace('const auto state = record->receipt.state;', '''const auto state = record->receipt.state;
            if (stage=="drain" && sample==120 && entry.scenario>=8) {
                auto print=[&](const char* tag,U a,U b,U c) {
                    fprintf(stderr,"PATH %lu %lu %lu %lu %lu %u %s %lu %lu %lu\\n", entry.group,entry.scenario,id,record->request.key.due,record->request.actor.value(),unsigned(state),tag,a,b,c);
                };
                if(auto p=i6::get<i6::Open>(record)) print("open",p->object,p->episode,p->end);
                if(auto p=i6::get<i6::Search>(record)) print("search",p->project,p->examined,unsigned(p->result));
                if(auto p=i6::get<i6::Plan>(record)) print("plan",p->project,p->generation,p->nodes.size());
                if(auto p=i6::get<i6::Proposal>(record)) print("proposal",p->participant,p->begin,p->end);
                if(auto p=i6::get<i6::Response>(record)) print("response",p->proposal,p->participant,unsigned(p->result));
                if(auto p=i6::get<i6::Close>(record)) print("close",p->project,p->generation,unsigned(p->result));
            }''')
(out/'p42_scenarios.hpp').write_text(header)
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
 ('        Bytes scratch(0);' if 'scratch = c.serialize_once(&scratch)' in Path('src/bond_campaign.cpp').read_text() else '        require(std::ranges::equal(original','check18'),
 ('        auto& root = *c.root;', 'checked18'),
 ('        c.root.reset();','reset19'),
 ('        status = restore_bonds(dest','released19'),
 ('        require(std::ranges::equal(copy','check19'),
 ('        r.verify_bond_image(*b, image);','check19'),
 ('        dest.root.swap(copy.root);','publish19')]
}.items():
    source=Path('src',tu+'.cpp').read_text()
    if tu=='bond_campaign':
        source=source.replace('if (processed)\n                continue;', '''if (processed) continue;
            fprintf(stderr,"CURSOR %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu\\n",tick,i,r.key.id,actor,peer,invitation->end,out.processed,budget.actions,out.decisions,budget.decisions);''')
        source=source.replace('if (!ledger.capable(peer) || !autonomy::select', '''fprintf(stderr,"ADMISSION %lu %lu %lu %u %d %d %d %d %d\\n",tick,person,peer,unsigned(act.verb),int(ledger.capable(peer)),int(bool(autonomy::select(view.options(),tick).choice)),int(ai.permit(world, owner, option.key,tick)),int(option.gates.allow()),int(option.signals[static_cast<std::size_t>(autonomy::Signal::memory)]));
                if (!ledger.capable(peer) || !autonomy::select''')
        source=source.replace('if (result.status == invalid_request)', '''fprintf(stderr,"RESULT %lu %lu %lu %u %u\\n",tick,person,peer,unsigned(act.verb),unsigned(result.status));
            if (result.status == invalid_request)''')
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
