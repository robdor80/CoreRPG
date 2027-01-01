// Included in the fixture's unnamed namespace after Registry and Image.
// Numeric observations only. This exporter never encodes a B4 request.
void dump_hash(const auto& data){
    constexpr char digits[]="0123456789abcdef";
    std::cout<<" ";
    for(auto byte:data)std::cout<<digits[byte>>4]<<digits[byte&15];
}
void dump_key(std::optional<AgendaKey> k){
    const auto v=k.value_or(AgendaKey{0,AgendaClass::control,0});
    std::cout<<" "<<bool(k)<<" "<<v.due<<" "<<unsigned(v.priority)<<" "<<v.id;
}
void writer_witness(const Stage& s,const Registry& reg,int sample){
    const auto& state=s.processes();
    const auto seal=ProcessProbe::authority(s);
    const auto& cat=seal->catalog();
    const auto& t=s.process_timeline();
    const auto native=ProcessProbe::root(s).block().lineage;
    check(seal->available(native));
    const auto catalog=encode(cat);check(bool(catalog));
    std::cout<<"SEAL "<<sample<<" "<<seal->generation();
    dump_hash(native.bytes);dump_hash(seal->digest());dump_hash(sha256(*catalog));dump_hash(sha256(seal->manifest()));
    std::cout<<"\n";
    for(const auto& [id,c]:state.events){
        const auto& a=state.attempts.at(c.attempt);
        const auto& terms=a.terms;
        const auto& rule=*cat.rule(c.rule);
        const auto* record=t.find(id);
        check(record&&record->request.key==c.key&&record->receipt.state==TimedState::accepted&&
              record->receipt.revision_before==c.revision&&record->receipt.revision_after==(state.births.contains(id)?state.births.at(id).after:c.revision)&&
              c.binding==seal->digest()&&c.rule==terms.rule&&c.version==rule.version);
        const auto key=std::pair{c.principal,c.serial};
        const bool automatic=c.kind==4||(c.kind==5&&c.cancellation!=Cancellation::voluntary);
        const W op=1U<<(c.kind-1);
        check(permits(cat,c.principal,c.actor,c.authority,c.provenance,op,terms.unit,c.rule,!automatic,false));
        auto grant=std::ranges::find_if(cat.writes,[&](const auto& g){
            return g.principal==c.principal&&g.actor==c.actor&&g.authority==c.authority&&g.provenance==c.provenance&&
                (g.mask&op)&&(!g.scope||g.scope==terms.unit)&&(!g.type_rule||g.type_rule==c.rule)&&!g.structural&&(!automatic||!g.consent);
        });
        check(grant!=cat.writes.end());
        const auto rate=c.rate.value_or(RateBinding{});
        if(c.rate)check(*seal->rate(rate.key)==rate);
        std::cout<<"INPUT "<<sample<<" "<<id<<" "<<c.key.due<<" "<<c.ordinal<<" "<<c.prefix<<" "<<c.previous_id<<" "<<c.revision;
        dump_key(c.frontier);
        std::cout<<" "<<unsigned(c.kind)<<" "<<unsigned(c.change)<<" "<<c.principal<<" "<<c.actor<<" "<<c.authority
                 <<" "<<c.provenance<<" "<<c.serial<<" "<<c.rule<<" "<<c.version<<" "<<terms.unit<<" "<<c.attempt
                 <<" "<<a.latest<<" "<<c.process<<" "<<c.generation<<" "<<c.cause<<" "<<rate.key<<" "<<rate.numerator
                 <<" "<<rate.denominator<<" "<<rule.duration_min<<" "<<rule.duration_max<<" "<<unsigned(c.cancellation)
                 <<" "<<c.control<<" "<<c.through<<" "<<unsigned(c.observed_trigger)<<" "<<unsigned(c.effective_trigger)
                 <<" "<<rule.changes<<" "<<grant->mask<<" "<<grant->scope<<" "<<grant->type_rule<<" "<<unsigned(grant->consent);
        if(c.kind==2)check(c.earliest==c.key.due+rule.duration_min&&c.latest==c.key.due+rule.duration_max);
        if(c.cause)check(t.find(c.cause)&&c.cause<id);
        if(c.control)check(t.find(c.control)&&c.control<id&&t.find(c.control)->request.key.priority==AgendaClass::control);
        if(automatic){
            check(c.actor==cat.source&&c.serial==id);
            std::cout<<" 0 0 0 0";dump_key({});std::cout<<" 0";
        }else{
            const auto& approval=state.history.at(key);
            const auto& cmd=approval.command;
            const auto& [q,ack]=state.dedup.at(key);
            check(q==cmd&&ack.request_event==id&&ack.event==(cmd.care?c.completed:id)&&
                  cmd.intent.roles==terms.roles&&cmd.verb==c.marker&&cmd.rate==rate.key&&cmd.generation==c.generation&&
                  cmd.attempt==(c.kind==1?0:c.attempt)&&cmd.process==(c.kind==3?c.process:0)&&
                  approval.authority==c.binding&&approval.tick==c.key.due&&approval.revision==c.revision);
            auto it=std::ranges::find(reg.admissions,approval,&Registry::Admission::approval);
            check(it!=reg.admissions.end());
            std::cout<<" "<<approval.epoch<<" "<<it->prefix<<" "<<it->last<<" "<<it->publication;
            dump_key(it->frontier);
            std::cout<<" "<<approval.consenting.size();
            for(U who:approval.consenting)std::cout<<" "<<who;
        }
        std::cout<<" "<<terms.roles.size();
        for(const auto& role:terms.roles){
            check(role.person&&!role.segment&&!role.quantity);
            std::cout<<" "<<role.role<<" "<<role.ordinal<<" "<<role.person;
        }
        std::cout<<" "<<rule.outcomes.size();
        for(const auto& o:rule.outcomes)std::cout<<" "<<unsigned(o.trigger)<<" "<<o.id<<" "<<unsigned(o.kind)<<" "<<o.continuation;
        std::cout<<"\nRESULT "<<sample<<" "<<id<<" "<<record->receipt.revision_after<<" "<<c.outcome<<" "<<c.quantity<<" "<<c.checkpoint<<" "<<c.completed;
        if(c.checkpoint){
            for(auto event:{c.checkpoint,c.completed}){
                const auto* step=t.find(event);check(step&&step->receipt.state==TimedState::accepted);
                const auto& req=step->request;
                const auto& part=std::get<AgendaCommitmentStep>(req.payload);
                const auto& op=part.operation;
                check(req.actor.value()==c.actor&&op.principal==c.principal&&op.authority==c.authority&&op.provenance==c.provenance);
                if(event==c.checkpoint)check(op.operation==CommitmentOperation::checkpoint&&part.effect()&&part.effect()->action_kind==704);
                else check(op.operation==CommitmentOperation::complete&&!part.effect());
                std::cout<<" "<<req.key.due<<" "<<op.commitment<<" "<<unsigned(op.operation)<<" "<<step->receipt.revision_before<<" "<<step->receipt.revision_after;
            }
        }
        std::cout<<"\n";
    }
    for(const auto& [ordinal,move]:state.movements){
        const auto& a=move.approval;
        const auto& q=a.command;
        check(a.binding==seal->digest()&&ordinal==a.last_publication+1);
        std::cout<<"MOVE "<<sample<<" "<<ordinal<<" "<<q.actor<<" "<<q.principal<<" "<<q.authority<<" "<<q.provenance
                 <<" "<<q.serial<<" "<<q.person<<" "<<q.from<<" "<<q.to<<" "<<a.type<<" "<<a.tick<<" "<<a.revision
                 <<" "<<a.epoch<<" "<<a.prefix<<" "<<a.previous_id<<" "<<a.last_publication;
        dump_key(a.frontier);std::cout<<"\n";
    }
}

template<class Reset>
void alternate_starts(Reset reset,Registry& reg,const Hash& auth){
    for(U rate:{1,5}){
        auto s=reset();check(bool(s));
        reg.receipts.clear();reg.admissions.clear();
        ProcessCommand q{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,3}},1}};
        reg.approve(*s,q,auth);check(bool(s->process(q)));
        q.verb=ProcessVerb::start;q.attempt=1;q.intent.serial=2;q.rate=rate;
        reg.approve(*s,q,auth);
        auto wrong=q;wrong.rate=rate==1?5:1;
        const Image before(*s);check(!s->process(wrong));before.verify(*s);
        const auto start=s->process(q);check(start&&s->advance_process(2));
        auto hold=q;hold.verb=ProcessVerb::change;hold.process=2;hold.generation=1;hold.rate=3;hold.intent.serial=3;
        reg.approve(*s,hold,auth);check(s->process(hold)&&s->advance_process(11));
        AgendaRequest r;r.key={11,AgendaClass::autonomous,s->last()+1};r.actor=EntityId{1};
        r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{3},EntityId{1},{},"stock","stock",1};
        check(s->fatal_source(r)&&s->fatal_control(3)&&s->ack(r));
        const auto& loss=s->processes().events.at(s->last());
        check(loss.observed_trigger==2&&loss.effective_trigger==4);
        const Image after(*s);reg.process_grants.clear();check(s->process(q)==start);after.verify(*s);
        writer_witness(*s,reg,rate==1?16:17);
    }
    reg.receipts.clear();reg.admissions.clear();
}

template<class Reset>
void cross_writer(Reset reset,const SegmentKey& segment,Registry& reg,const Hash& auth){
    using enum CohortVerb;
    for(auto verb:{materialize,shift,death}){
        for(int first:{0,1,2}){
            auto s=reset();check(bool(s));
            reg.receipts.clear();reg.cohort_reads.clear();reg.moves.clear();
            auto call=[&](int domain,U serial){
                if(domain==0){
                    ProcessCommand q{ProcessVerb::propose,{10,1,12,2,7,97,{{1,0,3}},serial}};
                    reg.approve(*s,q,auth);return bool(s->process(q));
                }
                if(domain==1){
                    MembershipCommand q{12,1,7,97,serial,2,1,2};
                    reg.approve(*s,q);return bool(s->move(q));
                }
                CohortCommand q{verb,segment,12,1,7,97,serial,1,verb==materialize?2U:0U,verb==shift?2U:0U};
                reg.approve(*s,q,auth);return bool(s->cohort(q));
            };
            check(call(first,71));
            const Image frozen(*s);
            for(int domain:{0,1,2}){
                check(call(domain,71)==(domain==first));frozen.verify(*s);
            }
        }
    }
    auto s=reset();check(bool(s));
    reg.receipts.clear();reg.cohort_reads.clear();reg.moves.clear();
    ProcessCommand q{ProcessVerb::propose,{10,1,12,2,7,97,{{1,0,3}},2}};
    reg.approve(*s,q,auth);const auto a=s->process(q);check(a&&s->advance_process(2));
    const auto& state=s->processes();
    check(state.events.at(2).serial==2&&state.events.at(2).principal==12&&state.dedup.size()==1);
    writer_witness(*s,reg,19);
    MembershipCommand move{12,1,7,97,72,2,1,2};
    reg.approve(*s,move);check(bool(s->move(move)));
    CohortCommand loss{death,segment,12,1,7,97,73,1,0,0};
    reg.approve(*s,loss,auth);check(bool(s->cohort(loss)));
    check(!state.available({12,74},3)&&state.available({12,74},4));
    const Image frozen(*s);reg.process_grants.clear();check(s->process(q)==a);frozen.verify(*s);
    std::cout<<"W14/W18/W04-17-19 same authorized identity, both directions, combined limit, automatic overlap and ACK PASS\n";
}
