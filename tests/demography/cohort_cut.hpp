#pragma once
#include "initiative_agenda.hpp"
#include "agenda_internal.hpp"
#include "demography_stage.hpp"
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace corerpg::psych::detail::demography::test {
// Characterize real cuts without assigning a new wire discriminant. Keep this
// independent of any proposed DMP encoder or reader.
inline void observe_cut(const Timeline& timeline, const CohortCommand& q,
                        const CohortReceipt& receipt, W flags, int cycle, U previous, U prefix) {
    auto require=[](bool pass) { if(!pass)throw std::runtime_error("invalid cohort cut"); };
    const auto* record=timeline.find(receipt.event);
    require(record && receipt.prefix==prefix && timeline.terminal_count()==prefix+1 &&
            receipt.event==previous+1 && receipt.event==timeline.last_agenda_id());
    const auto& r=record->request;
    const auto* cut=corerpg::detail::i6::demography_cut(r);
    const auto cause=q.segment.cls==1 ? U{0} : q.segment.origin;
    require(cut && cut->kind==static_cast<B>(q.verb) && !cut->process && !cut->generation &&
            cut->cause==cause && r.key==AgendaKey{receipt.tick,AgendaClass::autonomous,receipt.event} &&
            !r.lifecycle && r.actor.value()==q.actor && record->receipt.state==TimedState::accepted &&
            r.causes.size()==(cause?1u:0u) &&
            (!cause || r.causes.front()==AgendaCause{cause,CauseKind::association}));
    Bytes bytes;
    bool rejected=false;
    try { corerpg::detail::append_identity(bytes,*record,false); }
    catch(const std::invalid_argument& e) {
        rejected=std::string_view(e.what())=="private demography cut has no historical codec";
    }
    require(rejected && bytes.empty());
    std::cout<<"CUT,"<<cycle<<','<<flags<<','<<unsigned(cut->kind)<<','<<unsigned(q.segment.cls)
             <<','<<q.serial<<','<<q.quantity<<','<<prefix<<','<<previous<<','<<receipt.event
             <<','<<receipt.ordinal<<','<<receipt.tick<<','<<r.actor.value()<<','<<cause<<'\n';
}
}
