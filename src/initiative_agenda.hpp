#pragma once

#include "initiative_wire.hpp"

#include <corerpg/timeline.hpp>
#include <algorithm>

namespace corerpg::detail::i6 {

inline logistics::Act empty_logistics_act() {
    // Checked iterators allocate a proxy. The count constructor can report
    // allocation failure to the enclosing agenda operation.
    return {.operation = {}, .scope = {}, .peer = {}, .account = {},
            .lines = std::vector<logistics::Line>(0), .route = std::vector<logistics::Leg>(0)};
}

struct PayloadAccess {
    // The existing agenda envelope offers an owning pointer in its last
    // alternative. A tagged control block keeps AgendaRequest and Timeline
    // binary layouts intact. I6 data is never read as a logistics act.
    struct Extension {
        Act act;
        std::vector<std::uint8_t> bytes;
    };
    struct Deleter {
        const Extension* value;
        void operator()(const logistics::Act*) const noexcept { delete value; }
    };

    static logistics::Payload make(Act act, std::span<const std::uint8_t> bytes) {
        static const auto marker = empty_logistics_act();
        // The shared pointer's deleter must move without allocating.
        return logistics::Payload{std::shared_ptr<const logistics::Act>{
            &marker, Deleter{new Extension{std::move(act), {bytes.begin(), bytes.end()}}}}};
    }

    // In-memory-only candidate receipt. No historical wire tag is assigned.
    // The marker is distinct from every I6 and logistics payload.
    struct DemographyCut {
        std::uint8_t kind{};
        U process{}, generation{}, cause{};
        bool operator==(const DemographyCut&)const=default;
    };
    struct DemographyDeleter {
        const DemographyCut* value;
        void operator()(const logistics::Act*) const noexcept { delete value; }
    };
    static logistics::Payload make_demography(DemographyCut cut) {
        static const auto marker = empty_logistics_act();
        return logistics::Payload{std::shared_ptr<const logistics::Act>{
            &marker, DemographyDeleter{new DemographyCut{cut}}}};
    }
    static const DemographyCut* demography(const logistics::Payload& payload) noexcept {
        const auto* owned = std::get_deleter<DemographyDeleter>(payload.data);
        return owned ? owned->value : nullptr;
    }

    static logistics::Payload copy_logistics(const logistics::Act& act) {
        return logistics::Payload{std::make_shared<const logistics::Act>(act)};
    }

    static const Extension* get(const logistics::Payload& payload) noexcept {
        if (payload.act().operation != logistics::Operation{}) return nullptr;
        const auto* owned = std::get_deleter<Deleter>(payload.data);
        return owned ? owned->value : nullptr;
    }
};

inline const PayloadAccess::Extension* extension(const AgendaRequest& request) noexcept {
    const auto* payload = std::get_if<logistics::Payload>(&request.payload);
    return payload ? PayloadAccess::get(*payload) : nullptr;
}

inline const PayloadAccess::DemographyCut* demography_cut(const AgendaRequest& request) noexcept {
    const auto* payload = std::get_if<logistics::Payload>(&request.payload);
    return payload ? PayloadAccess::demography(*payload) : nullptr;
}

inline const logistics::Payload* logistics_payload(const AgendaRequest& request) noexcept {
    const auto* payload = std::get_if<logistics::Payload>(&request.payload);
    return payload && !PayloadAccess::get(*payload) && !PayloadAccess::demography(*payload) ? payload : nullptr;
}

inline const AgendaRecord* replenishment_for(const Timeline& timeline, const AgendaRequest& request) noexcept {
    const auto* payload = logistics_payload(request);
    if (!payload) return nullptr;
    const auto& act = payload->act();
    using enum logistics::Operation;
    const auto matches = [&](const AgendaRecord* candidate) {
        const auto* origin = candidate ? logistics_payload(candidate->request) : nullptr;
        return origin && origin->act().operation == replenish && origin->act().terms == act.terms &&
            candidate->request.actor == request.actor && candidate->receipt.state == TimedState::accepted;
    };
    if (act.operation == accept) {
        for (const auto& cause : request.causes) {
            if (cause.kind != CauseKind::association) continue;
            const auto* origin = timeline.find(cause.id);
            if (matches(origin)) return origin;
        }
    }
    if (act.operation == settle) {
        const auto* approval = timeline.find(act.previous);
        const auto* accepted = approval ? logistics_payload(approval->request) : nullptr;
        const auto* origin = timeline.find(act.prerequisite);
        if (accepted && accepted->act().operation == accept && accepted->act().root == act.root &&
            approval->receipt.state == TimedState::accepted && matches(origin) &&
            std::ranges::find(approval->request.causes, AgendaCause{act.prerequisite, CauseKind::association}) !=
                approval->request.causes.end()) return origin;
    }
    return nullptr;
}

inline AgendaClass priority(const Act& act) noexcept {
    if (std::holds_alternative<i7::Bond>(act) || std::holds_alternative<i7::Fact>(act)) return AgendaClass::control;
    if (const auto* link = std::get_if<i7::Link>(&act)) return i7::priority(*link);
    if (std::holds_alternative<Evaluation>(act) || std::holds_alternative<Search>(act) ||
        std::holds_alternative<Response>(act)) return AgendaClass::decision;
    if (std::holds_alternative<Withdraw>(act) || std::holds_alternative<Cancel>(act))
        return AgendaClass::control;
    return AgendaClass::autonomous;
}

inline bool request_valid(const AgendaRequest& request, const Act& act, U last) noexcept {
    if (request.lifecycle || request.key.priority != priority(act) || request.causes.size() > max_evidence)
        return false;
    const auto entity = [last](U id) { return id && id <= last; };
    const auto cause = [&](U id) {
        return id && id < request.key.id &&
            std::ranges::find(request.causes, id, &AgendaCause::id) != request.causes.end();
    };
    return std::visit([&](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, i7::Bond> || std::is_same_v<T, i7::Fact>) return i7::valid(value,request,last);
        else if constexpr (std::is_same_v<T, i7::Link>) return i7::valid(value, request);
        else if constexpr (std::is_same_v<T, Evaluation> || std::is_same_v<T, Open>)
            return entity(value.scope) && entity(value.object) && cause(value.episode) &&
                request.key.due < value.end;
        else {
            if (!cause(value.project)) return false;
            if constexpr (std::is_same_v<T, Search> || std::is_same_v<T, Plan>)
                return std::ranges::all_of(value.nodes, [&](const auto& n) {
                    return entity(n.actor) && (!n.argument || entity(n.argument));
                });
            else if constexpr (std::is_same_v<T, Proposal>)
                return entity(value.participant) && request.key.due < value.end;
            else if constexpr (std::is_same_v<T, Response>)
                return entity(value.participant) && value.participant == request.actor.value() && cause(value.proposal);
            else if constexpr (std::is_same_v<T, Leaf>)
                return cause(value.act);
            else if constexpr (std::is_same_v<T, Milestone>)
                return cause(value.receipt);
            else if constexpr (std::is_same_v<T, Withdraw>)
                return cause(value.proposal);
            else if constexpr (std::is_same_v<T, Hypothesis>)
                return std::ranges::all_of(value.sources, cause);
            else if constexpr (std::is_same_v<T, Review>)
                return cause(value.hypothesis) && cause(value.trial);
            else if constexpr (std::is_same_v<T, Credit>)
                return entity(value.participant) && cause(value.checkpoint);
            else
                return true;
        }
    }, act);
}

template<class T>
const T* get(const AgendaRecord* record) noexcept {
    const auto* value = record ? extension(record->request) : nullptr;
    return value ? std::get_if<T>(&value->act) : nullptr;
}

struct Work {
    const AgendaRecord* plan{}, *anchor{}, *proposal{}, *hypothesis{};
    std::uint8_t node{};
    explicit operator bool() const noexcept { return plan && anchor; }
};

inline Work work(const Timeline& timeline, const AgendaRecord* basis) noexcept {
    if (const auto* link = get<i7::Link>(basis); link && link->kind == i7::Kind::resume) {
        const auto* source = timeline.find(link->origin);
        if (!source || source->request.causes.size() != 1) return {};
        basis = timeline.find(source->request.causes.front().id);
    }
    const AgendaRecord* proposal = nullptr;
    if (const auto* response = get<Response>(basis)) {
        proposal = timeline.find(response->proposal);
        const auto* offer = get<Proposal>(proposal);
        if (!offer || offer->project != response->project || offer->terms != response->terms ||
            basis->receipt.state != TimedState::accepted || response->result != ResponseResult::accept)
            return {};
        basis = proposal;
    }
    if (get<Proposal>(basis)) {
        proposal = basis;
        basis = nullptr;
        for (const auto& cause : proposal->request.causes) {
            const auto* source = timeline.find(cause.id);
            if (get<Plan>(source) || get<Milestone>(source) || get<Hypothesis>(source)) basis = source;
        }
    }
    const AgendaRecord* hypothesis = nullptr;
    if (get<Hypothesis>(basis)) {
        hypothesis = basis;
        basis = nullptr;
        for (const auto& cause : hypothesis->request.causes) {
            const auto* source = timeline.find(cause.id);
            if (get<Plan>(source) || get<Milestone>(source)) basis = source;
        }
    }
    if (!proposal && !hypothesis && basis) {
        const auto* domain = std::get_if<organization::Payload>(&basis->request.payload);
        if (domain && domain->act().operation == organization::Operation::authorize_production) {
            basis = timeline.find(domain->act().basis);
            domain = basis ? std::get_if<corerpg::organization::Payload>(&basis->request.payload) : nullptr;
        }
        if (domain && domain->act().operation == organization::Operation::request_production) {
            const auto context = std::ranges::find_if(basis->request.causes, [&](const auto& edge) {
                const auto* source = timeline.find(edge.id);
                return edge.kind == CauseKind::association && (get<Plan>(source) || get<Milestone>(source));
            });
            if (context == basis->request.causes.end()) return {};
            basis = timeline.find(context->id);
        }
    }
    if (get<Plan>(basis)) return {basis, basis, proposal, hypothesis, 0};
    if (const auto* milestone = get<Milestone>(basis)) {
        for (const auto& cause : basis->request.causes) {
            const auto* plan = timeline.find(cause.id);
            if (get<Plan>(plan)) return {plan, basis, proposal, hypothesis, static_cast<std::uint8_t>(milestone->node + 1)};
        }
    }
    return {};
}

inline Work delivery_work(const Timeline& timeline, const AgendaRequest& request) noexcept {
    const auto* payload = logistics_payload(request);
    if (!payload) return {};
    const auto* opening = replenishment_for(timeline, request);
    if (!opening && payload->act().operation != logistics::Operation::replenish) return {};
    const auto& original = opening ? opening->request : request;
    for (const auto& cause : original.causes) {
        if (cause.kind != CauseKind::association) continue;
        const auto result = work(timeline, timeline.find(cause.id));
        if (result) return result;
    }
    return {};
}

} // namespace corerpg::detail::i6
