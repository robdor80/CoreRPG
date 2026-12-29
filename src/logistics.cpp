#include "initiative_agenda.hpp"
#include "agenda_internal.hpp"
#include "psychology_internal.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace corerpg::psych {
using namespace detail;
using namespace logistics;
using enum TimelineStatus;
namespace i6 = corerpg::detail::i6;

namespace {
constexpr typed::PropertyId stock_key{production::stock_property};
using AccountTotals = std::map<EntityId, U>;

struct Account {
    typed::TypeId type;
    U balance{}, capacity{};
    EntityId owner, custodian;
};

EntityId reference(const WorldState &world, EntityId id, typed::PropertyId property) {
    const auto value = typed::TypedState::property(world, id, property);
    const auto *scalar = value.value ? std::get_if<typed::ScalarValue>(&*value.value) : nullptr;
    const auto *ref = scalar ? std::get_if<typed::ReferenceValue>(scalar) : nullptr;
    return ref ? ref->entity : EntityId{};
}

std::optional<Account> account(const Root &root, EntityId id, bool replay = false) {
    const auto entity = typed::TypedState::entity(root.world, id);
    if (!entity || (!replay && entity->lifecycle != typed::Lifecycle::active)) return {};
    const auto *property = root.state().profile.schema.find_property({entity->type, stock_key});
    const auto *spec = property ? std::get_if<typed::ScalarSpec>(&property->value) : nullptr;
    if (!spec) return {};
    const auto value = typed::TypedState::property(root.world, id, stock_key);
    const auto *scalar = value.value ? std::get_if<typed::ScalarValue>(&*value.value) : nullptr;
    Account result{entity->type, 0, 0,
        reference(root.world, id, typed::PropertyId{production::owner_property}),
        reference(root.world, id, typed::PropertyId{production::custodian_property})};
    if (const auto *units = std::get_if<typed::UnsignedSpec>(spec)) {
        const auto *amount = scalar ? std::get_if<typed::UnsignedValue>(scalar) : nullptr;
        if (!amount && !replay) return {};
        result.balance = amount ? amount->amount.value() : 0;
        result.capacity = units->max.value();
    } else if (const auto *fixed = std::get_if<typed::FixedSpec>(spec)) {
        const auto *amount = scalar ? std::get_if<typed::FixedValue>(scalar) : nullptr;
        if ((!amount && !replay) || (amount && amount->raw.value() < 0) || fixed->max.value() < 0) return {};
        result.balance = amount ? static_cast<U>(amount->raw.value()) : 0;
        result.capacity = static_cast<U>(fixed->max.value());
    } else return {};
    return result;
}

U counted(const AccountTotals &totals, EntityId id) {
    const auto it = totals.find(id);
    return it == totals.end() ? 0 : it->second;
}

bool add(U &into, U value) {
    if (value > UINT64_MAX - into) return false;
    into += value;
    return true;
}

struct Delta {
    U add{}, remove{};
    bool apply(U &value) const {
        if (remove > value) return false;
        value -= remove;
        return logistics_add(value);
    }
private:
    bool logistics_add(U &value) const {
        if (add > UINT64_MAX - value) return false;
        value += add;
        return true;
    }
};

struct BalanceChange {
    Delta stock, outbound, inbound, cargo;
};

// Only touched totals are allocated before the world transaction. Updating
// existing nodes, merging prepared nodes and erasing zeros cannot allocate.
void publish(AccountTotals &live, AccountTotals &staged) {
    for (auto it = staged.begin(); it != staged.end();) {
        auto current = it++;
        if (auto old = live.find(current->first); old != live.end()) {
            if (current->second) old->second = current->second;
            else live.erase(old);
        } else if (current->second) live.insert(staged.extract(current));
    }
}

bool material(Operation op) noexcept {
    using enum Operation;
    return op == settle || op == load || op == receive || op == loss || op == transfer_custody || op == consume;
}

bool creates(Operation op) noexcept {
    return op == Operation::offer || op == Operation::need || op == Operation::reserve ||
           op == Operation::dependency || op == Operation::replenish;
}

bool is_demand(Operation op) noexcept { return op == Operation::need || op == Operation::replenish; }

bool active(const WorldState &world, EntityId id) {
    const auto row = typed::TypedState::entity(world, id);
    return row && row->lifecycle == typed::Lifecycle::active;
}

bool at_site(const WorldState &world, EntityId account, EntityId site) {
    auto place = world.container_of(account).container;
    if (!place.is_valid()) return true; // An account without structural placement uses the pack's route scope.
    for (std::size_t depth = 0; place.is_valid() && depth < max_depth; ++depth) {
        if (place == site) return true;
        place = world.container_of(place).container;
    }
    return false;
}

bool same_goods(const Line &term, const Line &cargo) noexcept {
    return !term.consideration && !cargo.consideration && term.source == cargo.source &&
           term.destination == cargo.destination && term.quantity == cargo.quantity && term.asset == cargo.asset;
}

// Match each term to a different line. The agenda has already bounded the manifest.
bool matches_offer(std::span<const Line> terms, std::span<const Line> manifest) noexcept {
    std::array<bool, max_lines> matched{};
    std::size_t count = 0;
    for (const auto &term : terms) {
        if (term.consideration) continue;
        std::size_t i = 0;
        while (i < manifest.size() && (matched[i] || !same_goods(term, manifest[i]))) ++i;
        if (i == manifest.size()) return false;
        matched[i] = true;
        ++count;
    }
    return count == manifest.size();
}

const Act* act_for(const Timeline &timeline, U id) {
    const auto *record = timeline.find(id);
    if (!record) return nullptr;
    const auto *payload = corerpg::detail::i6::logistics_payload(record->request);
    return payload ? &payload->act() : nullptr;
}

bool accepted(const Timeline &timeline, U id) {
    const auto *record = timeline.find(id);
    return record && record->receipt.state == TimedState::accepted;
}

bool visible(const Root &root, EntityId principal, EntityId object, U terms) {
    return object.is_valid() && root.policy().visible(root.world, principal, object, Purpose::inspection) &&
        root.policy().logistics_rules->permit(root.world, principal, object, Access::inspect, terms, root.timeline.now());
}

U sum_cargo(const LogisticsRow &row) {
    U result = 0;
    for (auto quantity : row.progress.cargo)
        if (!add(result, quantity)) return UINT64_MAX;
    return result;
}
} // namespace

TimelineStatus Campaign::provision(U id, U due, EntityId actor, const Act &act) {
    return provision_internal(id, due, actor, act, 0);
}

TimelineStatus Campaign::provision_internal(U id, U due, EntityId actor, const Act &act, U context) {
    if (!root || !root->policy().logistics_rules || (!context && (root->blocked() || root->vital_due())) ||
        (!root->capable(actor) && !root->timeline.find(id)) ||
        act.lines.size() > max_lines || act.route.size() > max_route) return invalid_request;
    try {
        AgendaRequest request;
        request.key = {due, control(act.operation) ? AgendaClass::control : AgendaClass::autonomous, id};
        request.actor = actor;
        request.payload = i6::PayloadAccess::copy_logistics(act);
        std::array causes{act.root, act.previous, act.prerequisite};
        std::ranges::sort(causes);
        U seen = 0;
        for (auto cause : causes) {
            if (cause == seen) continue;
            request.causes.push_back({cause, cause == act.prerequisite ? CauseKind::requires_success : CauseKind::association});
            seen = cause;
        }
        if (context && !std::ranges::binary_search(causes, context)) {
            request.causes.push_back({context, CauseKind::association});
            std::ranges::sort(request.causes, {}, &AgendaCause::id);
        }
        return root->timeline.schedule(root->world, request);
    } catch (const std::bad_alloc &) {
        return allocation_failure;
    }
}

std::optional<Progress> Campaign::logistics_progress(EntityId principal, U id) const {
    if (!root || !root->policy().logistics_rules || root->partial()) return {};
    const auto it = root->logistics.rows.find(id);
    const auto *origin = act_for(root->timeline, id);
    if (it == root->logistics.rows.end() || !origin) return {};
    const auto actor = root->timeline.find(id)->request.actor;
    const auto &progress = it->second.progress;
    if (principal != actor && principal != origin->peer && principal != progress.custodian &&
        principal != progress.executor) return {};
    if (!visible(*root, principal, origin->scope, origin->terms)) return {};
    auto result = progress;
    if (origin->expires && origin->expires <= now() &&
        (origin->operation == Operation::offer || origin->operation == Operation::reserve) &&
        (result.state == logistics::State::open || result.state == logistics::State::accepted ||
         result.state == logistics::State::reserved)) result.state = logistics::State::closed;
    if (principal != progress.custodian && principal != progress.executor) {
        result.location = {};
        result.cargo.clear();
    }
    if (!visible(*root, principal, result.custodian, origin->terms)) result.custodian = {};
    if (!visible(*root, principal, result.executor, origin->terms)) result.executor = {};
    return result;
}

std::optional<TimedState> Campaign::logistics_result(EntityId principal, U id) const {
    if (!root || !root->policy().logistics_rules || root->partial()) return {};
    const auto *act = act_for(root->timeline, id);
    if (!act) return {};
    const auto *record = root->timeline.find(id);
    if (principal != record->request.actor && !logistics_progress(principal, act->root ? act->root : id)) return {};
    return record->receipt.state;
}

std::optional<LogisticsReceipt> Campaign::logistics_receipt(EntityId principal, U id) const {
    const auto status = logistics_result(principal, id);
    if (!status || *status == TimedState::pending) return {};
    const auto &record = *root->timeline.find(id);
    const auto &act = *act_for(root->timeline, id);
    const auto *opening = !creates(act.operation) ? act_for(root->timeline, act.root) : &act;
    if (!opening || !visible(*root, principal, opening->scope, opening->terms) ||
        !visible(*root, principal, record.request.actor, opening->terms)) return {};
    const auto &rules = *root->policy().logistics_rules;
    const auto readable = [&](EntityId account) {
        if (!account.is_valid()) return true;
        if (rules.transit_account(root->world, account)) {
            const auto custodian = reference(root->world, account, typed::PropertyId{production::custodian_property});
            if (principal != custodian) return false;
        }
        return visible(*root, principal, account, opening->terms);
    };
    if (!readable(act.account) || (act.peer.is_valid() && !visible(*root, principal, act.peer, opening->terms)) ||
        !std::ranges::all_of(act.lines, [&](const auto &line) {
            return readable(line.source) && readable(line.destination) && readable(line.cargo) && readable(line.asset);
        }) || !std::ranges::all_of(act.route, [&](const auto &leg) { return readable(leg.from) && readable(leg.to); })) return {};
    if (!std::ranges::all_of(record.request.causes, [&](const auto &cause) {
            const auto *source = root->timeline.find(cause.id);
            return source && visible(*root, principal, source->request.actor, opening->terms);
        })) return {};
    return LogisticsReceipt{record.request.key, record.request.actor, act, record.receipt, record.request.causes};
}

Offers Campaign::supply_offers(EntityId principal, EntityId scope, EntityId resource, U after) const {
    Offers result{std::vector<U>(0), 0};
    if (root && root->policy().logistics_rules && !root->partial())
        supply_offers_internal(principal, scope, resource, after, result);
    return result;
}

void Campaign::supply_offers_internal(EntityId principal, EntityId scope, EntityId resource, U after,
                                     Offers &result) const {
    if (!principal.is_valid() || !visible(*root, principal, scope, 0) || !visible(*root, principal, resource, 0)) return;
    const auto item = account(*root, resource);
    if (!item) return;
    const auto &index = root->logistics.offers;
    auto it = index.lower_bound({principal, scope, item->type, 0, 0, 0});
    if (after) {
        const auto *prior = act_for(root->timeline, after);
        if (!prior || prior->peer != principal || prior->scope != scope) return;
        const auto previous = index.find({principal, scope, item->type, UINT32_MAX - prior->priority, prior->quantity, after});
        if (previous == index.end()) return;
        it = std::next(previous);
    }
    const auto belongs = [&] {
        return it != index.end() && std::get<0>(*it) == principal && std::get<1>(*it) == scope &&
            std::get<2>(*it) == item->type;
    };
    U last = 0;
    for (std::size_t visited = 0; visited < max_candidates && belongs(); ++visited, ++it) {
        last = std::get<5>(*it);
        const auto *offer = act_for(root->timeline, last);
        if (root->logistics.rows.find(last)->second.progress.state != logistics::State::open || offer->expires <= now())
            continue;
        if (!std::ranges::all_of(offer->lines, [&](const auto &line) {
                const auto balance = !root->policy().logistics_rules->transit_account(root->world, line.source) &&
                    root->policy().visible(root->world, principal, line.source, Purpose::inspection) ?
                    root->timeline.stock(root->world, line.source) : std::nullopt;
                const auto receiver = account(*root, line.destination);
                const auto inbound = counted(root->timeline.commitments_.held_receiving, line.destination);
                return balance && balance->available() >= line.quantity && receiver && receiver->balance <= receiver->capacity &&
                       inbound <= receiver->capacity - receiver->balance &&
                       line.quantity <= receiver->capacity - receiver->balance - inbound &&
                       visible(*root, principal, line.destination, offer->terms);
            })) continue;
        result.candidates.push_back(last);
    }
    if (belongs()) result.after = last;
}

bool Campaign::production_capacity(const AgendaCommitmentStep &step, production::Outcome outcome) const {
    const auto &holds = root->timeline.commitments_.held_receiving;
    const auto &rules = *root->policy().logistics_rules;
    for (const auto &movement : step.batch()->movements) {
        if (rules.transit_account(root->world, movement.stock)) return false;
        if (movement.reservation || (movement.when != production::Outcome::ordinary && movement.when != outcome)) continue;
        const auto reserved = counted(holds, movement.stock);
        if (!reserved) continue;
        const auto destination = account(*root, movement.stock);
        if (!destination || destination->balance > destination->capacity ||
            reserved > destination->capacity - destination->balance ||
            movement.quantity > destination->capacity - destination->balance - reserved) return false;
    }
    return true;
}

TimelineStatus Campaign::execute_logistics(const AgendaRequest &request, AgendaReceipt &receipt) {
    if (root->initiative_rules) {
        const auto work = i6::delivery_work(root->timeline, request);
        const auto* plan = i6::get<i6::Plan>(work.plan);
        if (plan && root->initiatives.controls.get(plan->project)) {
            receipt.state = TimedState::no_change;
            return completed;
        }
    }
    return root->logistics_transition(root->block(), request, receipt, false);
}

TimelineStatus Campaign::dispatch_logistics(const AgendaRecord &record) {
    if (record.receipt.state != TimedState::accepted) return no_change;
    const auto &act = std::get<Payload>(record.request.payload).act();
    const auto op = act.operation;
    const auto id = record.request.key.id;
    const auto root_id = op == Operation::offer || op == Operation::reserve ? id : act.root;
    const auto it = root->logistics.rows.find(root_id);
    if (it == root->logistics.rows.end() || it->second.progress.latest != id) return no_change;
    const auto &progress = it->second.progress;
    EntityId actor;
    U due = 0;
    Operation next{};
    if (op == Operation::offer || op == Operation::accept || op == Operation::reserve) {
        const auto *opening = act_for(root->timeline, root_id);
        actor = root->timeline.find(root_id)->request.actor;
        due = opening->expires;
        next = Operation::expire;
    } else if (progress.state == logistics::State::moving &&
               (op == Operation::load || op == Operation::arrive || op == Operation::resume ||
                op == Operation::reroute || op == Operation::loss)) {
        actor = progress.executor;
        due = progress.eta;
        next = Operation::arrive;
    } else return no_change;
    if (root->timeline.last_agenda_id() == UINT64_MAX) return capacity_failure;
    AgendaRequest pending;
    pending.key = {due, AgendaClass::autonomous, root->timeline.last_agenda_id() + 1};
    pending.actor = actor;
    auto follow = i6::empty_logistics_act();
    follow.operation = next;
    follow.root = root_id;
    follow.previous = id;
    pending.payload = i6::PayloadAccess::copy_logistics(follow);
    pending.causes = {{root_id, CauseKind::association}};
    if (id != root_id) pending.causes.push_back({id, CauseKind::association});
    return root->timeline.schedule(root->world, pending);
}

TimelineStatus Root::logistics_transition(const Block &block, const AgendaRequest &request, AgendaReceipt &receipt,
                                          bool replay) {
    using enum Operation;
    using LState = logistics::State;
    const auto &act = std::get<Payload>(request.payload).act();
    const auto op = act.operation;
    const auto actor = request.actor;
    const auto tick = request.key.due;
    const auto id = request.key.id;
    const auto reject = [&] {
        receipt.state = TimedState::rejected;
        receipt.rejection = ActionRejection::precondition_failed;
        return completed;
    };
    const auto &rules = *block.policy->logistics_rules;
    const bool new_row = creates(op);
    auto current = logistics.rows.find(act.root);
    const auto *origin = new_row ? &act : act_for(timeline, act.root);
    if (!origin || (!new_row && (current == logistics.rows.end() || act.previous != current->second.progress.latest)) ||
        (new_row && act.previous) || (!replay && !active(world, actor))) return reject();
    const auto author = new_row ? actor : timeline.find(act.root)->request.actor;
    const auto permit = [&](EntityId principal, EntityId object, Access access) {
        return object.is_valid() && (replay || (active(world, principal) && active(world, object) &&
            rules.permit(world, principal, object, access, origin->terms, tick)));
    };
    const auto route_open = [&](EntityId executor, const Leg &leg) {
        return replay || rules.traverse(world, executor, leg, origin->terms, tick);
    };
    const auto transit = [&](EntityId object) { return rules.transit_account(world, object); };
    LogisticsRow row;
    if (!new_row) row = current->second;
    auto &view = row.progress;
    std::map<EntityId, BalanceChange> changes;
    AccountTotals asset_holds;
    std::map<EntityId, EntityId> asset_updates;
    decltype(logistics.offers) new_offers;
    decltype(logistics.replenishment) replenishment;
    std::map<U, std::size_t> new_chains;
    LogisticsRow *linked = nullptr;
    std::optional<LogisticsRow> linked_update;
    const auto move = [&](EntityId from, EntityId to, U quantity) {
        const auto src = account(*this, from, replay);
        const auto dst = account(*this, to, replay);
        return from != to && src && dst && src->type == dst->type &&
            add(changes[from].stock.remove, quantity) && add(changes[to].stock.add, quantity);
    };
    const auto asset_here = [&](EntityId asset, EntityId site) {
        if (replay) {
            const auto prior = logistics.asset_locations.find(asset);
            return prior == logistics.asset_locations.end() || prior->second == site;
        }
        return active(world, asset) && rules.individual && rules.individual(world, asset) &&
            world.container_of(asset).container == site;
    };
    const auto colocated = [&](const Line &line) {
        const auto source = world.container_of(line.source).container;
        const auto destination = world.container_of(line.destination).container;
        return replay || !source.is_valid() || !destination.is_valid() ||
            at_site(world, line.source, destination) || at_site(world, line.destination, source);
    };
    const auto move_asset = [&](EntityId asset, EntityId from, EntityId to, U reservation = 0) {
        if (!asset.is_valid()) return true;
        const auto held = counted(logistics.asset_reservations, asset);
        return held == reservation && asset_here(asset, from) && asset_updates.try_emplace(asset, to).second;
    };
    const auto departure = [&](const Leg &leg, U remaining = 0) {
        const auto duration = remaining ? remaining : leg.duration;
        if (leg.from != view.location || !route_open(view.executor, leg) || duration > UINT64_MAX - tick)
            return false;
        view.state = LState::moving;
        view.eta = tick + duration;
        row.remaining_ticks = duration;
        return true;
    };
    const auto demand_amount = [&](U demand, U quantity, bool assign, bool delivered) {
        if (!demand) return true;
        auto found = logistics.rows.find(demand);
        if (found == logistics.rows.end() || !is_demand(act_for(timeline, demand)->operation) ||
            found->second.progress.state != LState::open) return false;
        linked = &found->second;
        linked_update.emplace(*linked);
        if (assign) {
            if (linked_update->assigned > linked_update->progress.outstanding ||
                quantity > linked_update->progress.outstanding - linked_update->assigned) return false;
            linked_update->assigned += quantity;
        } else {
            if (quantity > linked_update->assigned || quantity > linked_update->progress.outstanding) return false;
            linked_update->assigned -= quantity;
            if (delivered) {
                linked_update->progress.outstanding -= quantity;
                if (!linked_update->progress.outstanding) {
                    linked_update->progress.state = LState::closed;
                    linked_update->receivable = true;
                }
            }
        }
        linked_update->progress.latest = id;
        return true;
    };
    const auto can_dispatch = [&] { return permit(actor, origin->scope, Access::dispatch); };
    const auto can_manage = [&] { return (actor == author || actor == view.executor || actor == view.custodian) && can_dispatch(); };

    if (new_row && (!act.scope.is_valid() || !act.terms || !can_dispatch())) return reject();
    if (!new_row && view.state == LState::closed && op != consume) return reject();
    if (!new_row && op != expire && op != consume && origin->expires && tick >= origin->expires &&
        (origin->operation == offer || view.state == LState::reserved)) return reject();

    switch (op) {
    case offer: {
        if (act.root || !act.peer.is_valid() || actor == act.peer || act.expires <= tick ||
            !act.route.empty()) return reject();
        bool goods = act.lines.empty() && permit(actor, act.peer, Access::inspect);
        for (const auto &line : act.lines) {
            const auto source = account(*this, line.source, replay);
            const auto destination = account(*this, line.destination, replay);
            if (!source || !destination || source->type != destination->type || line.cargo.is_valid() ||
                transit(line.source) || transit(line.destination)) return reject();
            if (!line.consideration) {
                if (!permit(actor, line.source, Access::debit) || !permit(actor, act.peer, Access::inspect)) return reject();
                goods = true;
                new_offers.emplace(act.peer, act.scope, source->type, UINT32_MAX - act.priority, act.quantity, id);
            }
        }
        if (!goods) return reject();
        break;
    }
    case need:
    case replenish:
        if (act.root || !act.quantity || !account(*this, act.account, replay) || transit(act.account) ||
            !permit(actor, act.account, Access::receive) || !act.lines.empty() || !act.route.empty()) return reject();
        if (op == replenish) {
            const auto key = std::tuple{actor, act.scope, act.account, act.terms};
            const auto prior = logistics.replenishment.find(key);
            if (prior != logistics.replenishment.end() && logistics.rows.find(prior->second)->second.progress.outstanding)
                return reject();
            const auto balance = timeline.stock(world, act.account);
            if (!replay && (!block.policy->visible(world, actor, act.account, Purpose::inspection) ||
                !permit(actor, act.account, Access::inspect) || !balance || balance->available() >= act.quantity)) return reject();
            view.outstanding = replay ? receipt.intervention : act.quantity - balance->available();
            if (!view.outstanding || view.outstanding > act.quantity) return reject();
            receipt.intervention = view.outstanding;
            replenishment.emplace(key, id);
        } else view.outstanding = act.quantity;
        break;
    case accept:
        if (origin->operation != offer || actor != origin->peer || view.state != LState::open || !can_dispatch() ||
            act.terms != origin->terms) return reject();
        for (const auto &line : origin->lines)
            if (!permit(actor, line.consideration ? line.source : line.destination,
                        line.consideration ? Access::debit : Access::receive)) return reject();
        view.state = LState::accepted;
        break;
    case decline:
        if (origin->operation != offer || actor != origin->peer || view.state != LState::open) return reject();
        view.state = LState::closed;
        break;
    case revoke:
    case expire:
        if (op == revoke ? !can_manage() : actor != author || !origin->expires || tick != origin->expires)
            return reject();
        if (origin->operation == offer && (view.state == LState::open || view.state == LState::accepted)) {
            view.state = LState::closed;
            break;
        }
        if (origin->operation != reserve || view.state != LState::reserved) return reject();
        for (const auto &line : row.manifest)
            if (!add(changes[line.source].outbound.remove, line.quantity) ||
                !add(changes[line.destination].inbound.remove, line.quantity) ||
                !add(changes[line.cargo].inbound.remove, line.quantity)) return reject();
            else if (line.asset.is_valid()) {
                if (counted(logistics.asset_reservations, line.asset) != act.root) return reject();
                asset_holds.emplace(line.asset, 0);
            }
        if (!demand_amount(row.demand, sum_cargo(row), false, false)) return reject();
        std::ranges::fill(view.cargo, 0);
        view.state = LState::closed;
        break;
    case settle: {
        if (origin->operation != offer || view.state != LState::accepted || (actor != author && actor != origin->peer) ||
            !can_dispatch() || act.terms != origin->terms || (row.assigned && row.assigned != act.prerequisite)) return reject();
        bool escrow = row.assigned != 0;
        const Act *demand = nullptr;
        U delivered = 0;
        if (act.prerequisite) {
            auto related = logistics.rows.find(act.prerequisite);
            if (related == logistics.rows.end()) return reject();
            if (escrow) {
                if (related->second.settlement != act.root || related->second.progress.state != LState::arrived ||
                    !related->second.receivable || related->second.demand) return reject();
            } else {
                demand = act_for(timeline, act.prerequisite);
                if (!demand || !is_demand(demand->operation) || related->second.progress.state != LState::open ||
                    timeline.find(act.prerequisite)->request.actor != origin->peer) return reject();
            }
            linked = &related->second;
            linked_update.emplace(*linked);
        }
        for (const auto &line : origin->lines) {
            const auto debit = line.consideration ? origin->peer : author;
            const auto credit = line.consideration ? author : origin->peer;
            if (!permit(debit, line.source, Access::debit) || !permit(credit, line.destination, Access::receive))
                return reject();
            if (!line.consideration && demand && (line.destination != demand->account || !add(delivered, line.quantity)))
                return reject();
            if (!line.consideration && escrow) {
                const auto &manifest = linked_update->manifest;
                auto &stock = linked_update->progress.cargo;
                std::size_t i = 0;
                while (i < manifest.size() && (stock[i] != line.quantity || !same_goods(line, manifest[i]))) ++i;
                if (i == manifest.size()) return reject();
                const auto cargo = manifest[i].cargo;
                if ((!replay && !at_site(world, line.destination, linked_update->progress.location)) ||
                    !move(cargo, line.destination, line.quantity) ||
                    !move_asset(line.asset, cargo, line.destination) ||
                    !add(changes[cargo].cargo.remove, line.quantity) ||
                    !add(changes[line.destination].inbound.remove, line.quantity)) return reject();
                stock[i] = 0;
            } else if (!colocated(line) || !move(line.source, line.destination, line.quantity) ||
                       !move_asset(line.asset, line.source, line.destination)) return reject();
        }
        if (escrow) {
            if (sum_cargo(*linked_update)) return reject();
            linked_update->progress.state = LState::closed;
            linked_update->progress.latest = id;
        } else if (demand) {
            auto &pending = linked_update->progress;
            if (!delivered || linked_update->assigned > pending.outstanding ||
                delivered > pending.outstanding - linked_update->assigned) return reject();
            pending.outstanding -= delivered;
            pending.latest = id;
            if (!pending.outstanding) {
                pending.state = LState::closed;
                linked_update->receivable = true;
            }
        }
        view.state = LState::closed;
        break;
    }
    case reserve: {
        if (!act.peer.is_valid() || act.lines.empty() || act.route.empty() || act.expires <= tick ||
            !permit(act.peer, act.scope, Access::dispatch)) return reject();
        const auto *parent_need = act_for(timeline, act.root);
        if (act.root && (!parent_need || !is_demand(parent_need->operation))) return reject();
        if (act.prerequisite) {
            const auto *approval = act_for(timeline, act.prerequisite);
            if (approval && approval->operation == accept) {
                if (act.root || !accepted(timeline, act.prerequisite)) return reject();
                row.settlement = approval->root;
                const auto trade = logistics.rows.find(row.settlement);
                const auto *terms = act_for(timeline, row.settlement);
                if (trade == logistics.rows.end() || trade->second.assigned || trade->second.progress.state != LState::accepted ||
                    !terms || tick >= terms->expires || !matches_offer(terms->lines, act.lines)) return reject();
                linked = &trade->second;
                linked_update.emplace(*linked);
                linked_update->assigned = id;
            }
        }
        U total = 0;
        for (const auto &line : act.lines) {
            const auto source = account(*this, line.source, replay);
            const auto destination = account(*this, line.destination, replay);
            const auto cargo = account(*this, line.cargo, replay);
            if (!source || !destination || !cargo || line.consideration || cargo->type != source->type ||
                cargo->type != destination->type || !transit(line.cargo) || transit(line.source) || transit(line.destination) ||
                (!replay && (cargo->owner != source->owner || cargo->custodian != act.peer)) ||
                (!replay && (!at_site(world, line.source, act.route.front().from) ||
                    !at_site(world, line.destination, act.route.back().to))) ||
                (parent_need && line.destination != parent_need->account) ||
                !permit(actor, line.source, Access::debit) || !permit(actor, line.destination, Access::receive) ||
                !permit(act.peer, line.cargo, Access::receive) ||
                !add(changes[line.source].outbound.add, line.quantity) ||
                !add(changes[line.destination].inbound.add, line.quantity) ||
                !add(changes[line.cargo].inbound.add, line.quantity) || !add(total, line.quantity)) return reject();
            if (line.asset.is_valid() && (counted(logistics.asset_reservations, line.asset) ||
                !asset_here(line.asset, line.source) || !asset_holds.try_emplace(line.asset, id).second)) return reject();
            if (std::ranges::count(act.lines, line.cargo, &Line::cargo) != 1) return reject();
            view.cargo.push_back(line.quantity);
        }
        if (!demand_amount(act.root, total, true, false)) return reject();
        view.executor = view.custodian = act.peer;
        view.location = act.route.front().from;
        view.state = LState::reserved;
        row.manifest = act.lines;
        row.route = act.route;
        row.demand = act.root;
        row.receivable = true;
        break;
    }
    case load:
        if (origin->operation != reserve || actor != view.executor || view.state != LState::reserved ||
            !can_dispatch() || (!replay && (busy(actor) || timeline.commitments_.active_participants.contains(actor))) ||
            !departure(row.route.front())) return reject();
        for (const auto &line : row.manifest)
            if (!permit(author, line.source, Access::debit) || !permit(actor, line.cargo, Access::receive) ||
                (!replay && !at_site(world, line.source, view.location)) ||
                !move(line.source, line.cargo, line.quantity) ||
                !move_asset(line.asset, line.source, line.cargo, line.asset.is_valid() ? act.root : 0) ||
                !add(changes[line.source].outbound.remove, line.quantity) ||
                !add(changes[line.cargo].inbound.remove, line.quantity) ||
                !add(changes[line.cargo].cargo.add, line.quantity)) return reject();
            else if (line.asset.is_valid()) asset_holds.emplace(line.asset, 0);
        break;
    case arrive: {
        if (origin->operation != reserve || actor != view.executor || view.state != LState::moving || tick != view.eta ||
            view.leg >= row.route.size()) return reject();
        const auto &leg = row.route[view.leg];
        if (replay ? receipt.intervention == 1 : !can_dispatch() || !route_open(actor, leg)) {
            view.state = LState::paused;
            row.remaining_ticks = 1;
            view.eta = 0;
            receipt.intervention = 1;
            break;
        }
        view.location = leg.to;
        view.eta = 0;
        view.state = LState::arrived;
        row.remaining_ticks = 0;
        if (++view.leg < row.route.size() && (receipt.intervention == 2 || !departure(row.route[view.leg]))) {
            view.state = LState::paused;
            receipt.intervention = 2;
        }
        break;
    }
    case interrupt:
        if (origin->operation != reserve || !can_manage() || view.state != LState::moving || tick > view.eta) return reject();
        row.remaining_ticks = std::max<U>(1, view.eta - tick);
        view.eta = 0;
        view.state = LState::paused;
        break;
    case resume:
        if (origin->operation != reserve || actor != view.executor || !can_dispatch() || view.state != LState::paused ||
            view.leg >= row.route.size()) return reject();
        if (!departure(row.route[view.leg], row.remaining_ticks)) return reject();
        break;
    case reroute: {
        if (origin->operation != reserve || !can_manage() ||
            (view.state != LState::arrived && !(view.state == LState::paused && !row.remaining_ticks)) ||
            act.route.empty() || act.lines.size() != row.manifest.size()) return reject();
        for (std::size_t i = 0; i < row.manifest.size(); ++i) {
            auto &line = row.manifest[i];
            const auto destination = account(*this, act.lines[i].destination, replay);
            const auto cargo = account(*this, line.cargo, replay);
            if (!destination || !cargo || transit(act.lines[i].destination) || destination->type != cargo->type ||
                act.lines[i].source != line.cargo || act.lines[i].quantity != view.cargo[i] ||
                (!replay && !at_site(world, act.lines[i].destination, act.route.back().to)) ||
                !permit(actor, act.lines[i].destination, Access::receive) ||
                (row.settlement && act.lines[i].destination != line.source) ||
                (row.receivable && !add(changes[line.destination].inbound.remove, view.cargo[i])) ||
                !add(changes[act.lines[i].destination].inbound.add, view.cargo[i])) return reject();
            line.destination = act.lines[i].destination;
        }
        if (!demand_amount(row.demand, sum_cargo(row), false, false)) return reject();
        row.demand = row.settlement = 0;
        row.receivable = true;
        row.route = act.route;
        view.leg = 0;
        if (!departure(row.route.front())) return reject();
        break;
    }
    case receive:
    case loss: {
        if (origin->operation != reserve || !can_manage() || act.lines.empty() ||
            (op == receive && (view.state != LState::arrived || view.leg != row.route.size() || !row.receivable || row.settlement)) ||
            (op == loss && (view.state == LState::reserved || !act.terms))) return reject();
        U quantity = 0;
        for (const auto &out : act.lines) {
            const auto line = std::ranges::find(row.manifest, out.source, &Line::cargo);
            if (line == row.manifest.end() || out.asset != line->asset) return reject();
            auto &remaining = view.cargo[static_cast<std::size_t>(line - row.manifest.begin())];
            if (out.quantity > remaining || !add(quantity, out.quantity) ||
                (row.receivable && !add(changes[line->destination].inbound.remove, out.quantity)) ||
                !add(changes[out.source].cargo.remove, out.quantity)) return reject();
            if (op == receive) {
                if (out.destination != line->destination || !permit(actor, out.destination, Access::receive) ||
                    (!replay && !at_site(world, out.destination, view.location)) ||
                    !move(out.source, out.destination, out.quantity) || !move_asset(out.asset, out.source, out.destination)) return reject();
            } else {
                if (!(replay || rules.permit(world, actor, out.source, Access::loss, act.terms, tick)) ||
                    !add(changes[out.source].stock.remove, out.quantity) || !move_asset(out.asset, out.source, {})) return reject();
                // A product can credit a declared byproduct of deterioration
                // at an accredited waypoint. The recipe controls its units.
                if (out.destination.is_valid() && (act.lines.size() != 1 || !act.quantity || out.asset.is_valid() ||
                    view.state != LState::arrived || !account(*this, out.destination, replay) || transit(out.destination) ||
                    (!replay && (!at_site(world, out.destination, view.location) ||
                        !rules.deterioration || !rules.deterioration(world, out, act.quantity, act.terms) ||
                        !rules.permit(world, actor, out.destination, Access::loss, act.terms, tick))) ||
                    !permit(actor, out.destination, Access::receive) ||
                    !add(changes[out.destination].stock.add, act.quantity))) return reject();
                if (!out.destination.is_valid() && act.quantity) return reject();
            }
            remaining -= out.quantity;
        }
        if (!demand_amount(row.demand, quantity, false, op == receive)) return reject();
        if (!sum_cargo(row)) view.state = LState::closed;
        break;
    }
    case reject_cargo:
        if (origin->operation != reserve || view.state != LState::arrived || !row.receivable || !can_dispatch()) return reject();
        for (std::size_t i = 0; i < row.manifest.size(); ++i) {
            const auto &line = row.manifest[i];
            if (!permit(actor, line.destination, Access::receive) ||
                !add(changes[line.destination].inbound.remove, view.cargo[i])) return reject();
        }
        row.receivable = false;
        break;
    case handoff:
        if (origin->operation != reserve || view.state != LState::paused || actor != author ||
            act.peer == view.executor || !can_dispatch() || !permit(act.peer, origin->scope, Access::dispatch)) return reject();
        view.executor = act.peer;
        break;
    case transfer_custody: {
        if (origin->operation != reserve || !can_manage() || act.peer == view.custodian ||
            (view.state != LState::arrived && !(view.state == LState::paused && !row.remaining_ticks)) ||
            !permit(act.peer, view.location, Access::route) || !permit(view.custodian, view.location, Access::route) ||
            act.lines.size() != row.manifest.size()) return reject();
        const auto medium_present = [&](EntityId medium) {
            if (const auto occupation = occupations.find(medium);
                occupation != occupations.end() && occupation->second.location.is_valid()) {
                const auto site = confirmed_location(block, occupation->second);
                return site == view.location || (world.container_of(site).container.is_valid() && at_site(world, site, view.location));
            }
            return medium == view.location || (world.container_of(medium).container.is_valid() && at_site(world, medium, view.location));
        };
        // An unplaced account follows its typed custodian only after that medium's presence is verified.
        const auto account_present = [&](EntityId account, EntityId medium) {
            return at_site(world, account, medium) || at_site(world, account, view.location);
        };
        // Replay uses the accepted receipt and the reconstructed waypoint, since live placement may have changed.
        if (!replay && (!medium_present(view.custodian) || !medium_present(act.peer))) return reject();
        for (std::size_t i = 0; i < row.manifest.size(); ++i) {
            auto &line = row.manifest[i];
            const auto &target = act.lines[i];
            const auto before = account(*this, line.cargo, replay);
            const auto after = account(*this, target.destination, replay);
            if (target.source != line.cargo || target.quantity != view.cargo[i] || target.asset != line.asset || !before || !after ||
                !transit(target.destination) || (!replay && (before->owner != after->owner || before->custodian != view.custodian ||
                    after->custodian != act.peer || !account_present(target.source, view.custodian) ||
                    !account_present(target.destination, act.peer))) ||
                !permit(view.custodian, target.source, Access::debit) || !permit(act.peer, target.destination, Access::receive) ||
                !move(target.source, target.destination, view.cargo[i]) ||
                !move_asset(line.asset, target.source, target.destination) ||
                !add(changes[target.source].cargo.remove, view.cargo[i]) ||
                !add(changes[target.destination].cargo.add, view.cargo[i])) return reject();
            line.cargo = target.destination;
        }
        view.custodian = act.peer;
        break;
    }
    case deficit:
        if (!is_demand(origin->operation) || actor != author || !can_dispatch() || !view.outstanding ||
            (origin->expires && tick < origin->expires)) return reject();
        break;
    case dependency: {
        if (!act.prerequisite || !accepted(timeline, act.prerequisite) || !act.lines.empty() || !act.route.empty()) return reject();
        row.chain = id;
        row.depth = 1;
        if (act.root) {
            if (current == logistics.rows.end() || act_for(timeline, act.root)->operation != dependency) return reject();
            row.chain = current->second.chain;
            row.depth = current->second.depth + 1;
        }
        const auto size = logistics.chain_size.find(row.chain);
        if (row.depth > max_depth || (size != logistics.chain_size.end() && size->second >= max_chain)) return reject();
        new_chains.emplace(row.chain, size == logistics.chain_size.end() ? 1 : size->second + 1);
        break;
    }
    case consume: {
        if (!is_demand(origin->operation) || actor != author || view.outstanding || !row.receivable || act.lines.empty() || !can_dispatch())
            return reject();
        row.receivable = false;
        U quantity = 0;
        for (const auto &line : act.lines)
            if (line.source != origin->account || line.destination.is_valid() || transit(line.source) ||
                !permit(actor, line.source, Access::debit) || !add(changes[line.source].stock.remove, line.quantity) ||
                !move_asset(line.asset, line.source, {}) || !add(quantity, line.quantity)) return reject();
        if (quantity > origin->quantity) return reject();
        view.state = LState::closed;
        break;
    }
    }

    auto &ledger = timeline.commitments_;
    AccountTotals outgoing, incoming, custody;
    std::array<typed::CompositeEffect, 3 * max_lines> effects;
    std::array<typed::EntityTarget, 4 * max_lines + 1> participants;
    participants[0] = actor;
    std::size_t edits = 0, subjects = 1;
    for (const auto &[target, change] : changes) {
        U held = counted(ledger.held_stock, target), receiving = counted(ledger.held_receiving, target);
        U aboard = counted(logistics.custody, target);
        const auto current = account(*this, target, replay);
        if (!current || !change.outbound.apply(held) || !change.inbound.apply(receiving) || !change.cargo.apply(aboard))
            return reject();
        if (!replay) {
            U balance = current->balance;
            const auto unavailable = counted(ledger.held_stock, target) - change.outbound.remove;
            if (unavailable > balance || change.stock.remove > balance - unavailable ||
                !change.stock.apply(balance) || balance > current->capacity || held > balance ||
                receiving > current->capacity - balance || (transit(target) && aboard != balance)) return reject();
        }
        if (change.outbound.add || change.outbound.remove) outgoing.emplace(target, held);
        if (change.inbound.add || change.inbound.remove) incoming.emplace(target, receiving);
        if (change.cargo.add || change.cargo.remove) custody.emplace(target, aboard);
        if (target != actor) participants[subjects++] = target;
        if (change.stock.add == change.stock.remove) continue;
        const bool debit = change.stock.remove > change.stock.add;
        const auto amount = debit ? change.stock.remove - change.stock.add : change.stock.add - change.stock.remove;
        effects[edits++] = typed::EditEntity{target, typed::AdjustProperty{stock_key, amount, debit}};
    }
    for (const auto &[asset, destination] : asset_updates) {
        effects[edits++] = typed::SetContainment{asset, destination.is_valid() ?
            std::optional<typed::EntityTarget>{destination} : std::nullopt};
        if (asset != actor && !changes.contains(asset)) participants[subjects++] = asset;
    }
    const auto has_material = material(op) && (op != settle || !origin->lines.empty());
    if (has_material != (edits != 0) || (replay && receipt.revision_after - receipt.revision_before != U(edits != 0)))
        return reject();
    view.latest = id;
    std::map<U, LogisticsRow> new_rows;
    if (new_row) new_rows.try_emplace(id).first->second = std::move(row);
    if (!replay && edits) {
        const auto result = typed::TypedState::apply(world, typed::CompositeTransaction{
            1, state().profile.campaign, id, actor.value(), actor, origin->scope.value(), id, world.revision(), origin->terms,
            std::span{participants}.first(subjects), {}, std::span{effects}.first(edits)});
        if (result.status == typed::StateStatus::allocation_failure) return allocation_failure;
        if (result.status == typed::StateStatus::limit_exceeded) return capacity_failure;
        if (result.status != typed::StateStatus::ok) return reject();
        receipt.revision_after = result.revision_after;
    }
    publish(ledger.held_stock, outgoing);
    publish(ledger.held_receiving, incoming);
    publish(logistics.custody, custody);
    publish(logistics.asset_reservations, asset_holds);
    for (auto it = asset_updates.begin(); it != asset_updates.end();) {
        auto current = it++;
        if (auto old = logistics.asset_locations.find(current->first); old != logistics.asset_locations.end())
            old->second = current->second;
        else logistics.asset_locations.insert(asset_updates.extract(current));
    }
    logistics.rows.merge(new_rows);
    logistics.offers.merge(new_offers);
    if (!replenishment.empty()) {
        const auto &[key, request] = *replenishment.begin();
        if (auto existing = logistics.replenishment.find(key); existing != logistics.replenishment.end()) existing->second = request;
        else logistics.replenishment.merge(replenishment);
    }
    if (!new_row) current->second = std::move(row);
    if (linked_update) *linked = std::move(*linked_update);
    if (!new_chains.empty()) {
        const auto [key, count] = *new_chains.begin();
        if (auto existing = logistics.chain_size.find(key); existing != logistics.chain_size.end()) existing->second = count;
        else logistics.chain_size.merge(new_chains);
    }
    receipt.state = TimedState::accepted;
    return completed;
}

void Root::rebuild_logistics(const Block &block) {
    if (!block.policy->logistics_rules) return;
    for (auto id : timeline.event_ids_) {
        const auto &record = *timeline.find(id);
        if (record.receipt.state != TimedState::accepted || !corerpg::detail::i6::logistics_payload(record.request)) continue;
        auto receipt = record.receipt;
        require(logistics_transition(block, record.request, receipt, true) == completed && receipt == record.receipt);
    }
    for (const auto &property : state().properties) {
        if (property.key.second != stock_key || !block.policy->logistics_rules->transit_account(world, property.key.first))
            continue;
        const auto row = account(*this, property.key.first);
        require(row && row->balance == counted(logistics.custody, property.key.first));
    }
    for (const auto &[asset, location] : logistics.asset_locations)
        require(world.container_of(asset).container == location);
    for (const auto &[id, quantity] : timeline.commitments_.held_receiving) {
        const auto row = account(*this, id);
        require(row && row->balance <= row->capacity && quantity <= row->capacity - row->balance);
    }
    for (const auto &[id, quantity] : timeline.commitments_.held_stock) {
        const auto row = account(*this, id);
        require(row && quantity <= row->balance);
    }
}
} // namespace corerpg::psych
