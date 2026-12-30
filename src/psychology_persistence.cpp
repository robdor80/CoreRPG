#include "memory_wire.hpp"
#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include "persistence_internal.hpp"
#include "psychology_internal.hpp"
#include <corerpg/history.hpp>
#include <stdexcept>

namespace corerpg::psych {
using namespace detail;
using Status = CampaignArchiveStatus;
namespace i6 = corerpg::detail::i6;
namespace i7 = corerpg::detail::i7;
namespace {
constexpr std::size_t header = 224;
U get(View data, std::size_t at, unsigned width = 8) {
    require(at <= data.size() && width <= data.size() - at);
    U n = 0;
    for (unsigned i = 0; i < width; ++i)
        n |= U(data[at + i]) << (8 * i);
    return n;
}
void patch(Bytes &bytes, std::size_t at, U value, unsigned width) {
    for (unsigned i = 0; i < width; ++i)
        bytes[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
}
void append(Bytes &into, View data) { into.insert(into.end(), data.begin(), data.end()); }
void seal(Bytes &bytes) { put(bytes, corerpg::detail::save_checksum(bytes), 4); }
void check(View data) {
    require(data.size() >= 4);
    if (get(data, data.size() - 4, 4) != corerpg::detail::save_checksum(data.first(data.size() - 4)))
        throw Status::checksum_mismatch;
}
// The section framing changes; the structural, typed, origins and agenda
// codecs remain authoritative. Emit the inner frame in the destination
// vector so publication needs only one large destination allocation.
Bytes transcode(View source, View &block, const Block *output = nullptr, Bytes *scratch = nullptr,
                Bytes *mutable_frame = nullptr, View expected = {}) {
    const bool writing = output != nullptr;
    const auto block_size = output ? output->bytes : 0;
    const auto schema = output ? output->schema() : get(source, 8, 4) - 7;
    if (schema < 1 || schema > 7)
        throw Status::unsupported_version;
    const auto save_version = writing && output->independent_vital ? 12 : schema + 5, time_version = schema + 7;
    const auto storage = schema >= 5 ? ArchiveStorage::autonomy : ArchiveStorage::historical;
    const auto ceiling = archive_ceilings(storage);
    if (source.size() > ceiling.root_bytes)
        throw Status::limit_exceeded;
    require(source.size() >= header + 4);
    auto n = get(source, 24);
    require(n >= 108 && n <= source.size() - header - 4);
    auto save = source.subspan(header, n);
    const auto version = get(save, 8, 4);
    if (writing)
        require(version == 4 || version == 5);
    else {
        if (version != save_version || get(source, 8, 4) != time_version)
            throw Status::unsupported_version;
        check(source);
        check(save);
    }
    const U start = version == 4 ? 104 : 112;
    const auto typed = get(save, 96);
    const auto origins = version == 4 ? 0 : get(save, 104);
    if (typed > ceiling.typed_bytes || origins > ceiling.origin_bytes)
        throw Status::limit_exceeded;
    require(n >= start + 4 && origins <= n - start - 4 && typed <= n - start - 4 - origins);
    if (writing) {
        const auto framing = version == 4 ? 16U : 8U;
        if (block_size > ceiling.typed_bytes - typed || 8U > ceiling.typed_bytes - typed - block_size ||
            block_size > ceiling.root_bytes - source.size() ||
            framing > ceiling.root_bytes - source.size() - block_size)
            throw Status::limit_exceeded;
    }
    const auto pos = n - 4 - origins - typed;
    const auto core = writing ? typed : get(save, pos);
    if (!writing) {
        require(typed >= 48 && core <= typed - 48);
        block = save.subspan(pos + 8 + core, typed - 8 - core);
        require(get(block, 0, 4) == schema);
    }
    const auto new_size = writing ? n + 8 + block_size + (version == 4 ? 8 : 0)
                                  : n - (typed - core) - (origins ? 0 : 8);
    const auto source_version = get(source, 8, 4);
    const auto outer_version = writing && output->independent_vital ? i7::vital_version : writing && output->bonded ? i7::bond_version : writing && time_version == 14 && source_version >= 15 ? source_version
        : writing || schema >= 5 ? time_version : 7U;
    if (mutable_frame) {
        auto &frame = *mutable_frame;
        const auto typed_start = header + pos + (version == 4 ? 8 : 0);
        if (version == 4)
            frame.insert(frame.begin() + header + start, 8, 0);
        frame.insert(frame.begin() + typed_start, 8, 0);
        patch(frame, typed_start, core, 8);
        const auto block_start = typed_start + 8 + core;
        patch(frame, 8, outer_version, 4);
        patch(frame, 24, new_size, 8);
        patch(frame, header + 8, save_version, 4);
        patch(frame, header + 96, core + 8 + block_size, 8);
        const auto save_crc = header + new_size - 4;
        if (!expected.empty()) {
            // Compare the same patched frame without allocating space for the personal
            // section. Both CRCs cover the exact bytes compared here, including that
            // section. The inner and outer checksum slots are the only skipped ranges.
            require(expected.size() >= frame.size() + block_size);
            const View encoded{frame};
            const auto inner = save_crc - block_size;
            require(std::ranges::equal(encoded.first(block_start), expected.first(block_start)) &&
                    std::ranges::equal(encoded.subspan(block_start, inner - block_start),
                                       expected.subspan(block_start + block_size, inner - block_start)));
            Bytes chunk(0);
            output->append_to(chunk, expected.subspan(block_start, block_size));
            check(expected.subspan(header, new_size));
            check(expected);
            return Bytes(0);
        }
        const auto tail = frame.size();
        output->append_to(frame);
        std::rotate(frame.begin() + block_start, frame.begin() + tail, frame.end());
        patch(frame, save_crc, corerpg::detail::save_checksum(View{frame}.subspan(header, new_size - 4)), 4);
        patch(frame, frame.size() - 4, corerpg::detail::save_checksum(View{frame}.first(frame.size() - 4)), 4);
        return std::move(frame);
    }
    Bytes result(0);
    const auto size = source.size() - n + new_size;
    if (scratch) {
        result.swap(*scratch);
        result.clear();
        // Keep bounded headroom between a pending and a drained save.
        // Capacity never enters either checksum or the archive charge.
        if (result.capacity() < size)
            result.reserve(size + std::min<U>(size / 8, ceiling.root_bytes - size));
    } else result.reserve(size);
    append(result, source.first(8));
    put(result, outer_version, 4);
    append(result, source.subspan(12, 12));
    put(result, new_size, 8);
    append(result, source.subspan(32, header - 32));
    append(result, save.first(8));
    put(result, writing ? save_version : origins ? 5 : 4, 4);
    append(result, save.subspan(12, 84));
    put(result, writing ? core + 8 + block_size : core, 8);
    if (writing || origins)
        put(result, origins, 8);
    append(result, save.subspan(start, pos - start));
    if (writing)
        put(result, core, 8);
    append(result, save.subspan(pos + (writing ? 0 : 8), core));
    if (writing)
        output->append_to(result);
    append(result, save.subspan(n - 4 - origins, origins));
    put(result, corerpg::detail::save_checksum(View{result}.subspan(header)), 4);
    require(result.size() == header + new_size);
    append(result, source.subspan(header + n, source.size() - header - n - 4));
    seal(result);
#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL != 0
    return Bytes(result.begin(), result.end());
#else
    return result;
#endif
}

void describe_production(Bytes &out, const Policy &p) {
    if (p.production_manifest.empty()) return;
    require(p.production_manifest.size() <= 4096);
    put(out, 1, 4);
    put(out, p.production_manifest.size(), 4);
    append(out, p.production_manifest);
}

void describe_logistics(Bytes &out, const Policy &policy) {
    if (!policy.logistics_rules) return;
    const auto &rules = *policy.logistics_rules;
    require(!policy.production_manifest.empty() && rules.permit && rules.transit_account && rules.traverse &&
            !rules.manifest.empty() && rules.manifest.size() <= 4096);
    put(out, 1, 4);
    put(out, rules.manifest.size(), 4);
    append(out, rules.manifest);
}

void describe_initiative(Bytes &out, const initiative::Catalog &catalog, const Policy &policy,
                         U last_entity) {
    auto bytes = i6::descriptor(catalog);
    if (!bytes || catalog.player.value() > last_entity ||
        !policy.logistics_rules || !policy.autonomy_rules || !policy.social_rules)
        throw Status::profile_incompatible;
    const auto &autonomy = *policy.autonomy_rules;
    for (const auto &rule : catalog.rules) {
        if (rule.scope.value() > last_entity || rule.object.value() > last_entity ||
            rule.goal > policy.social_rules->definitions.size() ||
            std::ranges::any_of(std::span{rule.alternatives}.first(rule.alternative_count),
                [last_entity](const auto& entry) { return entry.person.value() > last_entity; }) ||
            std::ranges::find(autonomy.catalog, rule.action, &autonomy::Rule::action) == autonomy.catalog.end())
            throw Status::profile_incompatible;
    }
    for (const auto &method : catalog.methods) {
        if (method.eligible_action &&
            std::ranges::find(autonomy.catalog, method.eligible_action, &autonomy::Rule::action) == autonomy.catalog.end())
            throw Status::profile_incompatible;
    }
    for (const auto &task : catalog.tasks) {
        if (task.domain == initiative::Domain::activity || task.domain == initiative::Domain::production) {
            const auto operation = std::ranges::find(autonomy.catalog, task.operation, &autonomy::Rule::action);
            const auto procedure = std::ranges::find(autonomy.procedures, task.operation, &autonomy::Procedure::action);
            if (operation == autonomy.catalog.end() || procedure == autonomy.procedures.end() ||
                operation->version != task.operation_version ||
                (task.domain == initiative::Domain::production && !procedure->recipe_version))
                throw Status::profile_incompatible;
            if (const auto* participant = std::get_if<initiative::ParticipantOption>(&task.parameters);
                participant && (participant->person.value() > last_entity ||
                    procedure->contact == autonomy::Contact::individual))
                throw Status::profile_incompatible;
        } else if (task.domain == initiative::Domain::organization) {
            const auto& order = std::get<initiative::ProductionOrder>(task.parameters);
            const auto procedure = std::ranges::find(autonomy.procedures, order.recipe, &autonomy::Procedure::action);
            if (task.operation != static_cast<unsigned>(organization::Operation::request_production) ||
                task.operation_version != 1 || order.site.value() > last_entity ||
                procedure == autonomy.procedures.end() || !procedure->automated || procedure->site != order.site)
                throw Status::profile_incompatible;
        } else if (task.domain == initiative::Domain::logistics &&
                   (task.operation != static_cast<unsigned>(logistics::Operation::replenish) || task.operation_version != 1))
            throw Status::profile_incompatible;
    }
    put(out, i6::descriptor_version, 4);
    put(out, bytes->size(), 4);
    append(out, *bytes);
}

void describe_adaptation(Bytes& out, View manifest, U cut) {
    if (manifest.empty() || !manifest.front() || manifest.size() > i7::max_manifest)
        throw Status::profile_incompatible;
    put(out, 1, 4);
    put(out, cut, 8);
    put(out, manifest.size(), 2);
    out.insert(out.end(), manifest.begin(), manifest.end());
}

void check_request(const Block &b, const AgendaRequest &r) {
    require(!r.lifecycle || !r.lifecycle->expires_at || r.key.due < *r.lifecycle->expires_at);
    for (auto id : audience(r)) {
        auto selection = b.policy->select(r, id);
        require(selection && selection->valid());
        (void)b.profile(selection->profile);
    }
}
} // namespace

void detail::describe_vital_manifest(Bytes& out, View manifest, U cut) {
    describe_adaptation(out, manifest, cut);
}

Status Root::load_core(View bytes, const typed::Profile &profile, PersistenceLimits limits,
                       const typed::AdmissionCatalog *publication, const ContentCatalog *catalog, Bytes *scratch, View *personal) {
    const auto version = get(bytes, 8, 4);
    if (!(version == i7::vital_version && seal && seal->independent_vital) && (profile.save_budget.storage == ArchiveStorage::autonomy ?
        (version < 12 || version > 16 + unsigned(bool(initiative_rules)) + unsigned(bool(adaptation)) + unsigned(bool(seal))) : version != 7))
        return Status::unsupported_version;
    // The continuity codec can decode directly to the new timeline's nodes.
    // The old campaign and the decoded nodes remain separate until publication.
    Timeline nodes;
    nodes.state_.development_charge = timeline.state_.development_charge;
    nodes.state_.development_frozen = timeline.state_.development_frozen;
    auto *staged = personal ? &nodes : nullptr;
    auto decoded = CampaignPersistence::decode(bytes, limits, &profile, true, personal, staged, bool(initiative_rules));
    if (decoded.status != Status::success)
        return decoded.status;
    // The decoded snapshot owns all records. Release the temporary core frame
    // before constructing the second timeline and its validation indexes.
    if (scratch) Bytes(0).swap(*scratch);
    return CampaignPersistence::restore_checked(*decoded.snapshot, world, rng, timeline, limits,
        publication ? &publication->catalog : catalog, &profile, publication, staged, bool(initiative_rules));
}

CampaignArchiveBytes Root::encode_core(const CampaignArchiveSnapshot &snapshot, PersistenceLimits limits) {
    return CampaignPersistence::serialize_profiled(snapshot, limits);
}

std::shared_ptr<const Block> Root::rebuild(const Policy &p, Lineage lineage, View data) {
    return rebuild(p, lineage, data, nullptr);
}
std::shared_ptr<const Block> Root::rebuild(const Policy &p, Lineage lineage, View data,
                                           const Block *prior) {
    return rebuild(p, lineage, data, prior, nullptr);
}
std::shared_ptr<const Block> Root::rebuild(const Policy &p, Lineage lineage, View data,
                                           const Block *prior, std::vector<const AgendaRecord*>* vital_prefixes) {
    const bool expanded = state().profile.save_budget.storage == ArchiveStorage::autonomy;
    if ((expanded && !p.body_rules) || (p.organization_rules ? (p.organization_rules->continuity.empty() ? 1 : 2) : 0) !=
        timeline.state_.organizations ||
        (p.organization_rules && (!expanded || !p.autonomy_rules)) ||
        (!p.production_manifest.empty() != timeline.state_.production) ||
        (p.logistics_rules.has_value() != timeline.state_.logistics))
        throw Status::profile_incompatible;
    require(lineage != Lineage{});
    auto b = std::make_shared<Block>();
    auto descriptor = std::make_shared<Bytes>(0);
    auto encoded = describe(p, state().profile);
    if (expanded) describe_autonomy(encoded, p);
    describe_organizations(encoded, p);
    describe_production(encoded, p);
    describe_logistics(encoded, p);
    if (initiative_rules)
        describe_initiative(encoded, *initiative_rules, p, world.entity_count());
    if (adaptation) {
        require(initiative_rules && adaptation_cut <= timeline.last_agenda_id());
        describe_adaptation(encoded, *adaptation, adaptation_cut);
        b->adaptation = adaptation;
        b->adaptation_cut = adaptation_cut;
    }
    if (seal) {
        require((adaptation || seal->independent_vital) && seal->lineage == lineage && seal->authority->available(lineage));
        require(timeline.state_.independent_vital == seal->independent_vital);
        if (seal->independent_vital) {
            describe_vital_manifest(encoded, seal->vital_manifest, seal->migration.activation_id);
            b->independent_vital = true;
        }
        require(HistoryPersistence::hash(encoded)==seal->descriptor);
        append(encoded, seal->annex);
        b->bonded = true;
        seed_bonds();
    }
    b->initiative_rules = initiative_rules;
    descriptor->swap(encoded);
    for (const auto &row : timeline.commitments_.held_stock)
        require(timeline.stock(world, row.first).has_value());
    b->descriptor = descriptor;
    b->policy = std::make_shared<Policy>(p);
    b->expanded = expanded;
    b->bytes = 40 + b->descriptor->size() + (p.memory_rules ? 12 : 0) + (p.social_rules ? 16 : 0) +
        (p.body_rules ? 12 : 0) + (expanded ? 4 : 0);
    b->lineage = lineage;
    if (data.empty()) {
        b->activation = timeline.last_agenda_id();
        if (p.memory_rules)
            b->memories.activation = b->activation;
        if (p.social_rules)
            b->society.activation = b->activation;
        if (p.body_rules)
            b->bodies.activation = b->activation;
        if (!b->fits(state()))
            throw Status::limit_exceeded;
        rebuild_organization(*b, vital_prefixes);
        rebuild_logistics(*b);
        return b;
    }
    require(data.size() >= 40 && get(data, 0, 4) == b->schema());
    const auto descriptor_size = get(data, 4, 4);
    require(descriptor_size <= data.size() - 40);
    if (descriptor_size != b->descriptor->size() && initiative_rules)
        throw Status::profile_incompatible;
    require(descriptor_size == b->descriptor->size() && data.size() >= b->bytes);
    if (!std::ranges::equal(data.subspan(16, 16), lineage.bytes) ||
        !std::ranges::equal(data.subspan(40, b->descriptor->size()), *b->descriptor))
        throw Status::profile_incompatible;
    b->activation = get(data, 32);
    U episodes = 0, edges = 0, goals = 0;
    const U meta = 40 + b->descriptor->size();
    if (p.memory_rules) {
        b->memories.activation = get(data, meta);
        require(b->memories.activation >= b->activation && b->memories.activation <= timeline.last_agenda_id());
        episodes = get(data, meta + 8, 4);
    }
    if (p.social_rules) {
        b->society.activation = get(data, meta + 12);
        require(b->society.activation >= b->memories.activation &&
                b->society.activation <= timeline.last_agenda_id());
        edges = get(data, meta + 20, 4);
        goals = get(data, meta + 24, 4);
        require(goals <= 65536 && (initiative_rules || goals <= episodes) && edges <= 12 * episodes);
    }
    U bodies = 0;
    if (p.body_rules) {
        b->bodies.activation = get(data, meta + 28);
        require(b->bodies.activation >= b->society.activation &&
                b->bodies.activation <= timeline.last_agenda_id());
        bodies = get(data, meta + 36, 4);
    }
    const auto intentions = expanded ? get(data, meta + 40, 4) : 0;
    auto owners = get(data, 8, 4);
    auto total = get(data, 12, 4);
    require(b->activation <= timeline.last_agenda_id() && owners <= state().entities.size() &&
            total <= max_pairs && episodes <= total && intentions <= owners &&
            bodies <= owners && 25 * bodies + 22 * owners + 25 * total + episodes * episode_bytes + 28 * edges +
                54 * goals + intentions * intention_bytes <= data.size() - b->bytes);
    if (intentions) require(p.autonomy_rules.has_value());
    // Verify receipt order once, then locate pairs by binary search over the
    // fixed-width tail. Never allocate using counts from the variable rows.
    auto tail = data.last(total * 25);
    auto pair_at = [&](U i) { return Pair{get(tail, i * 25), EntityId{get(tail, i * 25 + 8)}}; };
    for (U i = 1; i < total; ++i)
        require(pair_at(i - 1) < pair_at(i));
    auto receipt = [&](Pair k) -> std::optional<Receipt> {
        U lo = 0, hi = total;
        while (lo < hi) {
            const auto mid = lo + (hi - lo) / 2;
            if (pair_at(mid) < k)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo == total || pair_at(lo) != k)
            return {};
        return Receipt{get(tail, lo * 25 + 16), static_cast<Outcome>(tail[lo * 25 + 24])};
    };
    // Check method bindings and complete bundles before passing a payload to
    // any pack callback that assumes a particular kind of checkpoint.
    rebuild_activities(*b);
    rebuild_logistics(*b);
    U after = 0;
    for (U i = 0; i < timeline.event_ids_.size(); ++i) {
        const auto id = timeline.event_ids_[i];
        const auto &event = *timeline.find(id);
        const auto &r = event.request;
        if (std::holds_alternative<AgendaDecisionWake>(r.payload))
            require(expanded && p.autonomy_rules.has_value());
        require(event.receipt.revision_before >= after);
        after = event.receipt.revision_after;
        if (initiative_rules) replay_initiative(*b, event);
        if (!b->selected(r))
            continue;
        check_request(*b, r);
        U j = 0;
        for (auto owner : audience(r)) {
            const auto where = AgendaPropagationCursor{i, j++};
            const Pair k{id, owner};
            auto result = receipt(k);
            if (where < cursor())
                require(result.has_value());
            if (where >= cursor()) {
                require(i + 1 == timeline.event_ids_.size() && r.key.due == timeline.now());
                if (where > cursor())
                    require(!result);
            }
            auto plan = p.select(r, owner);
            require(plan && plan->valid());
            const auto shelf = b->shelf(r, owner);
            require(b->memories.reserve(shelf) && b->society.reserve(owner, b->plan(r, owner)));
            if (p.body_rules)
                b->reserve_body(r, owner);
            b->reserve(owner, plan->permits_enrollment);
            if (!result)
                continue;
            require(result->revision_before == after);
            Decision decision{Outcome::denied};
            if (result->outcome == Outcome::denied) {
                require(event.receipt.state == TimedState::accepted);
            } else {
                decision = decide(*b, event, owner, true, result->outcome == Outcome::applied);
                require(decision.outcome == result->outcome);
            }
            if (decision.changed()) {
                require(after < world.revision());
                ++after;
            }
            b->record(k, *result, decision.row, plan->permits_enrollment, true);
            b->finish(r, owner, decision, true);
            require(b->society.edges <= edges && b->society.goals <= goals);
            require(b->bytes <= data.size() && b->owners <= owners && b->memories.count <= episodes);
        }
        if (i >= cursor().event && !audience(r).empty())
            require(after == world.revision());
    }
    if (intentions) {
        const auto image = data.subspan(data.size() - total * 25 - intentions * intention_bytes,
                                        intentions * intention_bytes);
        const auto processed = current();
        EntityId previous;
        for (U i = 0; i < intentions; ++i) {
            const auto row = image.subspan(i * intention_bytes, intention_bytes);
            const EntityId actor{get(row, 0)};
            autonomy::Intention intent{get(row, 8),
                {static_cast<std::uint32_t>(get(row, 16, 4)), static_cast<std::uint32_t>(get(row, 20, 4)),
                 get(row, 24), EntityId{get(row, 32)}}, get(row, 40), get(row, 48)};
            const auto *event = timeline.find(intent.id);
            require(actor > previous && b->row(actor) && event && event->request.actor == actor &&
                    std::holds_alternative<AgendaDecisionWake>(event->request.payload) &&
                    event->receipt.state == TimedState::no_change &&
                    event->request.key.due < intent.expires &&
                    (!processed || event->request.key < processed->request.key));
            const auto &created = std::get<AgendaDecisionWake>(event->request.payload);
            require(!created.requested_action || created.requested_action == intent.key.action);
            const auto &registry = p.autonomy_rules->catalog;
            const auto rule = std::ranges::lower_bound(registry, intent.key.action, {}, &autonomy::Rule::action);
            require(rule != registry.end() && rule->action == intent.key.action && rule->version == intent.key.version &&
                    rule->destination == intent.key.destination && rule->begin <= event->request.key.due &&
                    intent.expires <= rule->end);
            if (intent.key.goal) {
                const auto *person = b->society.find(actor);
                require(rule->objective && person && intent.key.goal <= person->goals.size() &&
                        person->goals[intent.key.goal - 1].goal.definition == rule->objective);
            } else require(!rule->objective);
            if (intent.review) {
                const auto *review = timeline.find(intent.review);
                require(review && review->request.actor == actor &&
                        review->request.key.due > event->request.key.due && review->request.key.due <= intent.expires);
                const auto *wake = std::get_if<AgendaDecisionWake>(&review->request.payload);
                require(wake && wake->trigger == DecisionTrigger::boundary && review->request.causes.size() == 1);
                const auto *basis = timeline.find(review->request.causes.front().id);
                require(basis && basis->request.actor == actor &&
                    basis->request.key >= event->request.key &&
                    std::holds_alternative<AgendaDecisionWake>(basis->request.payload));
            }
            previous = actor;
            b->set_intention(actor, intent);
        }
    }
    require(b->bodies.owners == bodies && b->pairs == total && b->owners == owners && b->bytes == data.size());
    // Replay is complete. The journals are no longer mutable. Share only exact
    // matches, keeping the new policy, reservations and derived counters.
    if (prior && prior->lineage == lineage) {
        if (b->memories.same(prior->memories))
            b->memories.journals = prior->memories.journals;
        if (b->bodies.same(prior->bodies))
            b->bodies.rows = prior->bodies.rows;
    }
    const auto at = [&](U i) {
        return std::pair{pair_at(i), Receipt{get(tail, i * 25 + 16), static_cast<Outcome>(tail[i * 25 + 24])}};
    };
    U index = 0;
    bool identical = prior && prior->lineage == lineage && total && prior->pairs == total;
    if (identical)
        prior->receipts.each([&](Pair k, Receipt r) {
            identical = identical && index < total && at(index) == std::pair{k, r};
            ++index;
        });
    if (identical && index == total)
        b->receipts = prior->receipts;
    else
        b->receipts.assign_sorted(total, at);
    for (const auto &[id, record] : timeline.pending_) {
        if (std::holds_alternative<AgendaDecisionWake>(record.request.payload))
            require(expanded && p.autonomy_rules.has_value());
        if (!b->selected(record.request))
            continue;
        check_request(*b, record.request);
        for (auto recipient : audience(record.request)) {
            auto plan = p.select(record.request, recipient);
            require(plan && plan->valid());
            require(b->memories.reserve(b->shelf(record.request, recipient)));
            require(b->society.reserve(recipient, b->plan(record.request, recipient)));
            if (p.body_rules)
                b->reserve_body(record.request, recipient);
            b->reserve(recipient, plan->permits_enrollment);
            if (!b->fits(state()))
                throw Status::limit_exceeded;
        }
    }
    rebuild_pending_initiatives(*b);
    if (!b->fits(state()))
        throw Status::limit_exceeded;
    // Replay is a stricter row parser: the only acceptable encoding is the
    // canonical image of the independently reconstructed states and receipts.
    for (const auto &[actor, slot] : occupations)
        require(slot.proposal && b->row(actor));
    Bytes scratch(0);
    b->append_to(scratch, data);
    rebuild_organization(*b, vital_prefixes);
    if (seal) verify_bonds();
    return b;
}
void Root::verify_bond_image(const Block &b, View image) const {
    // The unpublished core has not been attached to b yet. Its typed state can
    // be borrowed as-is for the normal synchronous serializer.
    require(!state().psychology && b.bonded && (b.schema() == 7 || b.independent_vital) && !timeline.advancing_);
    const auto limits = timeline.state_.agenda->limits;
    require(image.size() <= limits.max_bytes);
    CampaignArchiveSnapshot source{Persistence::capture(world, rng), timeline.state_};
    const auto framing = source.campaign.format_version == 4 ? 16U : 8U;
    auto archive = CampaignPersistence::encode_frame(source, limits, nullptr, b.bytes + framing,
        &timeline, bool(b.initiative_rules), bool(b.adaptation), image);
    require(archive.status == Status::success);
    View data;
    transcode(archive.bytes, data, &b, nullptr, &archive.bytes, image);
}

struct Snapshot::Core {
    std::optional<CampaignArchiveSnapshot> snapshot;
    Bytes frame = Bytes(0);
    bool development_image{};
};

Snapshot Campaign::capture() const {
    if (!root)
        throw std::logic_error("Campaign is closed");
    Snapshot result;
    auto core = std::make_shared<Snapshot::Core>();
    if (root->development_state || root->development_pending) {
        core->frame = serialize_once();
        if (core->frame.empty()) return {};
        core->development_image = true;
        result.block = root->state().psychology;
        result.core = std::move(core);
        return result;
    }
    // Freeze the validated structural frame and agenda while the writer is idle.
    // The immutable personal tree is still shared with the writer.
    if (root->block().bonded) {
        const auto &t = root->timeline;
        if (t.advancing_) throw std::logic_error("campaign snapshot during agenda execution");
        CampaignArchiveSnapshot source{Persistence::capture(root->world, root->rng), t.state_};
        auto state = std::make_shared<State>(root->state());
        result.block = std::move(state->psychology);
        source.campaign.typed_ = std::move(state);
        auto archive = CampaignPersistence::serialize_versioned(source, t.state_.agenda->limits,
            nullptr, 0, &t, bool(result.block->initiative_rules), bool(result.block->adaptation));
        if (archive.status != Status::success)
            return {};
        core->frame.swap(archive.bytes);
        result.core = std::move(core);
        return result;
    }
    core->snapshot.emplace(CampaignPersistence::capture(root->world, root->rng, root->timeline));
    // Detach the legacy flat numeric tables once at capture. Later edits
    // retain the indexed, uniquely owned transfer path even with a live save.
    auto state = std::make_shared<State>(root->state());
    result.block = std::move(state->psychology);
    core->snapshot->campaign.typed_ = std::move(state);
    result.core = std::move(core);
    return result;
}
Bytes Campaign::serialize_once(Bytes *scratch) const {
    if (!root)
        throw std::logic_error("Campaign is closed");
    const auto &t = root->timeline;
    const auto &block = root->block();
    if (block.schema() != 7 && !block.independent_vital)
        return capture().serialize_once(scratch);
    if (t.advancing_) throw std::logic_error("campaign snapshot during agenda execution");
    const auto &config = *t.state_.agenda;
    if (scratch && scratch->capacity()) {
        const auto accounting = usage();
        const auto unused_streams = config.reserved_streams - accounting.streams;
        const auto committed_agenda = t.charged_bytes_ - root->ledger.bytes - t.pending_.size() *
            corerpg::detail::agenda_receipt_size(t.state_.evolution.has_value());
        const auto image_bytes = accounting.root_charge - accounting.reserved - config.entry_bytes -
            unused_streams * 16 + committed_agenda;
        if (scratch->capacity() < image_bytes)
            Bytes(0).swap(*scratch);
    }
    // This synchronous path can borrow agenda nodes while the single writer is idle.
    // A retained capture still owns its own immutable copy.
    auto archive = [&] {
        CampaignArchiveSnapshot source{Persistence::capture(root->world, root->rng), t.state_};
        auto state = std::make_shared<State>(root->state());
        state->psychology.reset();
        source.campaign.typed_ = std::move(state);
        const auto framing = source.campaign.format_version == 4 ? 16U : 8U;
        return CampaignPersistence::serialize_versioned(source, config.limits, scratch, block.bytes + framing,
            &t, bool(block.initiative_rules), bool(block.adaptation));
    }();
    if (archive.status != Status::success)
        return Bytes(0);
    View data;
    auto image = transcode(archive.bytes, data, &block, scratch, &archive.bytes);
    if (root->development_state)
        return development::pack(std::move(image), *root->development_state,
            std::min(config.limits.max_bytes, archive_ceilings(config.storage).root_bytes));
    if (root->development_pending && HistoryPersistence::hash(image) != root->seal->migration.target)
        return {};
    return image;
}
Bytes Snapshot::serialize() const {
    // Shared captures remain fully reusable and immutable.
    return Snapshot(*this).serialize_once();
}
Bytes Snapshot::serialize_once(Bytes *scratch) && {
    if (!core || !block)
        return Bytes(0);
    // The frozen frame is immutable even if a copy of the snapshot survives.
    if (core->development_image) {
        auto image = core->frame;
        core.reset();
        return image;
    }
    if (!core->snapshot) {
        View data;
        auto image = transcode(core->frame, data, block.get(), scratch);
        core.reset();
        return image;
    }
    const auto &snapshot = *core->snapshot;
    const bool reuse = scratch && block->schema() == 7;
    auto archive = CampaignPersistence::serialize_versioned(snapshot, snapshot.timeline.agenda->limits,
        reuse ? scratch : nullptr, reuse ? block->bytes + (snapshot.campaign.format_version == 4 ? 16 : 8) : 0,
        nullptr, bool(block->initiative_rules), bool(block->adaptation));
    if (archive.status != Status::success)
        return Bytes(0);
    // The core frame owns the complete campaign and agenda now. In a
    // transient save this releases the flat terminal/pending vectors before
    // reserving the final image. Other snapshot holders keep their copies.
    core.reset();
    View data;
    return transcode(archive.bytes, data, block.get(), scratch, reuse ? &archive.bytes : nullptr);
}
View Root::decode(View v8, const typed::Profile &profile, PersistenceLimits limits,
                  const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    const auto storage = profile.save_budget.storage;
    const auto version = get(v8, 8, 4);
    if (version >= 12 && storage != ArchiveStorage::autonomy)
        throw Status::unsupported_version;
    if ((version == i7::vital_version) != bool(seal && seal->independent_vital) ||
        (version != i7::vital_version && ((version >= i6::time_version) != bool(initiative_rules) ||
        (version >= i7::time_version) != bool(adaptation) ||
        (version == i7::bond_version) != bool(seal) || version > i7::bond_version)))
        throw Status::unsupported_version;
    if (version < 12 && storage == ArchiveStorage::autonomy)
        throw Status::profile_incompatible;
    const auto ceiling = archive_ceilings(storage);
    if (v8.size() > std::min(limits.max_bytes, ceiling.root_bytes))
        throw Status::limit_exceeded;
    if (version >= 12 && v8.size() >= header + 4 &&
        (get(v8, 96) > ceiling.agenda_bytes || get(v8, 120) > limits.max_bytes ||
         get(v8, 120) > profile.save_budget.limits.max_bytes || v8.size() > get(v8, 120)))
        throw Status::limit_exceeded;
    View data;
    if (version >= 14) {
        // Read structural and personal sections from the checked input in
        // place. Restore still stages the complete new root before publishing.
        const auto status = load_core(v8, profile, limits, publication, catalog, nullptr, &data);
        if (status != Status::success)
            throw status;
        return data;
    }
    auto v7 = transcode(v8, data);
    auto status = load_core(v7, profile, limits, publication, catalog, &v7);
    if (status != Status::success)
        throw status;
    return data;
}
Status Campaign::restore(View v8, const typed::Profile &profile, const Policy &p, Lineage lineage,
                         PersistenceLimits limits, const typed::AdmissionCatalog *publication,
                         const ContentCatalog *catalog) {
    try {
        auto candidate = std::make_unique<Root>();
        View data = candidate->decode(v8, profile, limits, publication, catalog);
        auto block = candidate->rebuild(p, lineage, data);
        attach(*candidate, std::move(block));
        if (root && root->seal) return Status::profile_incompatible;
        root.swap(candidate);
        return Status::success;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}
Status Campaign::upgrade(View v8, const typed::Profile &profile, const Policy &p, Lineage lineage,
                         Migration &report, PersistenceLimits limits,
                         const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    if (!p.memory_rules || profile.save_budget.storage != ArchiveStorage::historical)
        return Status::profile_incompatible;
    try {
        Policy old = p;
        if (p.body_rules)
            old.body_rules.reset();
        else if (p.social_rules)
            old.social_rules.reset();
        else
            old.memory_rules.reset();
        Campaign copy;
        const auto status = copy.restore(v8, profile, old, lineage, limits, publication, catalog);
        if (status != Status::success)
            return status;
        auto b = std::make_shared<Block>(copy.root->block());
        b->policy = std::make_shared<Policy>(p);
        auto descriptor = std::make_shared<Bytes>(0);
        auto encoded = describe(p, profile);
        descriptor->swap(encoded);
        b->bytes += (p.body_rules ? 12 : p.social_rules ? 16 : 12) + descriptor->size() - b->descriptor->size();
        b->descriptor = descriptor;
        const auto activation = copy.root->timeline.last_agenda_id();
        if (p.body_rules)
            b->bodies.activation = activation;
        else if (p.social_rules)
            b->society.activation = activation;
        else
            b->memories.activation = activation;
        if (!b->fits(copy.root->state()))
            return Status::limit_exceeded;
        attach(*copy.root, b);
        auto image = copy.capture().serialize();
        const Migration candidate{v8.size(), image.size(), activation, HistoryPersistence::hash(v8),
                                  HistoryPersistence::hash(image)};
        const auto result = restore(image, profile, p, lineage, limits, publication, catalog);
        if (result == Status::success)
            report = candidate;
        return result;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}
Status Campaign::create(const CampaignSnapshot &core, const AgendaConfig &config,
                        const typed::Profile &profile, const Policy &policy, Lineage lineage,
                        const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    try {
        CampaignArchiveSnapshot source;
        source.campaign = core;
        source.timeline.agenda = config;
        source.timeline.evolution.emplace();
        source.timeline.temporal_version = 1;
        source.timeline.commitments = true;
        source.timeline.organizations = policy.organization_rules ? (policy.organization_rules->continuity.empty() ? 1 : 2) : 0;
        source.timeline.production = !policy.production_manifest.empty();
        source.timeline.logistics = policy.logistics_rules.has_value();
        if (config.storage != profile.save_budget.storage)
            return Status::profile_incompatible;
        const auto bytes = Root::encode_core(source, profile.save_budget.limits);
        if (bytes.status != Status::success)
            return bytes.status;
        if (config.storage == ArchiveStorage::autonomy) {
            auto candidate = std::make_unique<Root>();
            const auto status = candidate->load_core(bytes.bytes, profile, profile.save_budget.limits, publication, catalog);
            if (status != Status::success) return status;
            auto block = candidate->rebuild(policy, lineage, {});
            attach(*candidate, std::move(block));
            if (root && root->seal) return Status::profile_incompatible;
            root.swap(candidate);
            return Status::success;
        }
        Migration report;
        return migrate(bytes.bytes, profile, policy, lineage, report, profile.save_budget.limits, publication,
                       catalog);
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}

Status Campaign::expand_storage(View original, const AgendaConfig &config, const typed::Profile &profile,
                                const Policy &policy, Lineage lineage, Migration &report,
                                const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    if (config.storage != ArchiveStorage::autonomy || profile.save_budget.storage != config.storage ||
        !policy.body_rules || policy.organization_rules)
        return Status::profile_incompatible;
    try {
        if (get(original, 8, 4) != 11) return Status::unsupported_version;
        auto historical = profile;
        historical.save_budget.storage = ArchiveStorage::historical;
        auto limits = historical.save_budget.limits;
        limits.max_bytes = std::min(limits.max_bytes, archive_ceilings(ArchiveStorage::historical).root_bytes);
        historical.save_budget.limits = limits;
        Campaign source;
        const auto restored = source.restore(original, historical, policy, lineage, limits, publication, catalog);
        if (restored != Status::success) return restored;
        auto snapshot = source.capture();
        auto core = *snapshot.core->snapshot;
        core.timeline.agenda = config;
        auto encoded = Root::encode_core(core, profile.save_budget.limits);
        if (encoded.status != Status::success) return encoded.status;
        core = {};
        source.root.reset();
        snapshot.core.reset();
        Campaign copy;
        copy.root = std::make_unique<Root>();
        const auto rebound = copy.root->load_core(encoded.bytes, profile, profile.save_budget.limits, publication, catalog);
        if (rebound != Status::success) return rebound;
        auto rebound_block = std::make_shared<Block>(*snapshot.block);
        auto descriptor = std::make_shared<Bytes>(0);
        auto canonical = describe(policy, copy.root->state().profile);
        describe_autonomy(canonical, policy);
        descriptor->swap(canonical);
        rebound_block->expanded = true;
        rebound_block->bytes += 4 + descriptor->size() - rebound_block->descriptor->size();
        rebound_block->descriptor = std::move(descriptor);
        if (!rebound_block->fits(copy.root->state())) return Status::limit_exceeded;
        const auto activation = copy.root->timeline.last_agenda_id();
        attach(*copy.root, std::move(rebound_block));
        const auto image = copy.capture().serialize();
        copy.root.reset();
        const Migration comparison{original.size(), image.size(), activation,
            HistoryPersistence::hash(original), HistoryPersistence::hash(image)};
        const auto verified = restore(image, profile, policy, lineage, profile.save_budget.limits, publication, catalog);
        if (verified == Status::success) report = comparison;
        return verified;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}
Status Campaign::enable_organizations(View original, const typed::Profile &profile, const Policy &policy,
                                     Lineage lineage, Migration &report, PersistenceLimits limits,
                                     const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    if (!policy.organization_rules || !policy.production_manifest.empty() ||
        profile.save_budget.storage != ArchiveStorage::autonomy)
        return Status::profile_incompatible;
    try {
        const auto version = get(original, 8, 4);
        const bool extension = !policy.organization_rules->continuity.empty();
        if (version != 12 && !(version == 13 && extension)) return Status::unsupported_version;
        Policy previous = policy;
        if (version == 12) previous.organization_rules.reset();
        else {
            previous.organization_rules->continuity.clear();
            previous.organization_rules->suitability = nullptr;
            previous.organization_rules->expected_performance = nullptr;
            previous.organization_rules->training_pass = nullptr;
        }
        Campaign copy;
        const auto status = copy.restore(original, profile, previous, lineage, limits, publication, catalog);
        if (status != Status::success) return status;
        auto block = std::make_shared<Block>(copy.root->block());
        auto descriptor = std::make_shared<Bytes>(describe(policy, copy.root->state().profile));
        describe_autonomy(*descriptor, policy);
        describe_organizations(*descriptor, policy);
        block->bytes += descriptor->size() - block->descriptor->size();
        block->descriptor = std::move(descriptor);
        block->policy = std::make_shared<Policy>(policy);
        if (!block->fits(copy.root->state())) return Status::limit_exceeded;
        copy.root->timeline.state_.organizations = extension ? 2 : 1;
        attach(*copy.root, std::move(block));
        const auto image = copy.serialize_once();
        const Migration comparison{original.size(), image.size(), copy.last_agenda_id(),
            HistoryPersistence::hash(original), HistoryPersistence::hash(image)};
        copy.root.reset();
        const auto result = restore(image, profile, policy, lineage, limits, publication, catalog);
        if (result == Status::success) report = comparison;
        return result;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}
Status Campaign::enable_production(View original, const typed::Profile &profile, const Policy &policy,
                                   Lineage lineage, Migration &report, PersistenceLimits limits,
                                   const typed::AdmissionCatalog *publication, const ContentCatalog *catalog,
                                   const Policy *previous_policy) {
    if (policy.production_manifest.empty() || policy.logistics_rules || !policy.organization_rules ||
        policy.organization_rules->continuity.empty() || profile.save_budget.storage != ArchiveStorage::autonomy)
        return Status::profile_incompatible;
    try {
        if (get(original, 8, 4) != 14) return Status::unsupported_version;
        Policy previous = previous_policy ? *previous_policy : policy;
        previous.production_manifest.clear();
        Campaign copy;
        const auto status = copy.restore(original, profile, previous, lineage, limits, publication, catalog);
        if (status != Status::success) return status;
        auto block = std::make_shared<Block>(copy.root->block());
        auto descriptor = std::make_shared<Bytes>(describe(policy, copy.root->state().profile));
        describe_autonomy(*descriptor, policy);
        describe_organizations(*descriptor, policy);
        describe_production(*descriptor, policy);
        block->bytes = block->bytes - block->descriptor->size() + descriptor->size();
        block->descriptor = std::move(descriptor);
        block->policy = std::make_shared<Policy>(policy);
        if (!block->fits(copy.root->state())) return Status::limit_exceeded;
        copy.root->timeline.state_.production = true;
        attach(*copy.root, std::move(block));
        const auto image = copy.serialize_once();
        const Migration comparison{original.size(), image.size(), copy.last_agenda_id(),
            HistoryPersistence::hash(original), HistoryPersistence::hash(image)};
        copy.root.reset();
        const auto result = restore(image, profile, policy, lineage, limits, publication, catalog);
        if (result == Status::success) report = comparison;
        return result;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}

Status Campaign::enable_logistics(View original, const typed::Profile &profile, const Policy &policy,
                                  Lineage lineage, Migration &report, PersistenceLimits limits,
                                  const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    if (!policy.logistics_rules || policy.production_manifest.empty() || profile.save_budget.storage != ArchiveStorage::autonomy)
        return Status::profile_incompatible;
    try {
        if (get(original, 8, 4) != 15) return Status::unsupported_version;
        Policy previous = policy;
        previous.logistics_rules.reset();
        Campaign copy;
        const auto status = copy.restore(original, profile, previous, lineage, limits, publication, catalog);
        if (status != Status::success) return status;
        auto block = std::make_shared<Block>(copy.root->block());
        auto descriptor = std::make_shared<Bytes>(*block->descriptor);
        describe_logistics(*descriptor, policy);
        block->bytes += descriptor->size() - block->descriptor->size();
        block->descriptor = std::move(descriptor);
        block->policy = std::make_shared<Policy>(policy);
        if (!block->fits(copy.root->state())) return Status::limit_exceeded;
        copy.root->timeline.state_.logistics = true;
        attach(*copy.root, std::move(block));
        const auto image = copy.serialize_once();
        const Migration comparison{original.size(), image.size(), copy.last_agenda_id(),
            HistoryPersistence::hash(original), HistoryPersistence::hash(image)};
        copy.root.reset();
        const auto result = restore(image, profile, policy, lineage, limits, publication, catalog);
        if (result == Status::success) report = comparison;
        return result;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}

Status Campaign::enable_initiative(View original, const typed::Profile &profile, const Policy &policy,
    const initiative::Catalog &rules, Lineage lineage, Migration &report, PersistenceLimits limits,
    const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    if (!policy.logistics_rules || profile.save_budget.storage != ArchiveStorage::autonomy)
        return Status::profile_incompatible;
    try {
        if (original.size() < 12 || get(original, 8, 4) != 16) return Status::unsupported_version;
        Campaign copy;
        const auto status = copy.restore(original, profile, policy, lineage, limits, publication, catalog);
        if (status != Status::success) return status;
        auto block = std::make_shared<Block>(copy.root->block());
        auto descriptor = std::make_shared<Bytes>(*block->descriptor);
        describe_initiative(*descriptor, rules, policy, copy.root->world.entity_count());
        block->bytes += descriptor->size() - block->descriptor->size();
        if (!block->fits(copy.root->state())) return Status::limit_exceeded;
        block->descriptor = std::move(descriptor);
        block->initiative_rules = std::make_shared<const initiative::Catalog>(rules);
        attach(*copy.root, std::move(block));
        const auto image = copy.serialize_once();
        if (image.empty()) return Status::limit_exceeded;
        const Migration comparison{original.size(), image.size(), copy.last_agenda_id(),
            HistoryPersistence::hash(original), HistoryPersistence::hash(image)};
        copy.root.reset();
        const auto result = restore_initiative(image, profile, policy, rules, lineage, limits, publication, catalog);
        if (result == Status::success) report = comparison;
        return result;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}

Status Campaign::restore_initiative(View image, const typed::Profile &profile, const Policy &policy,
    const initiative::Catalog &rules, Lineage lineage, PersistenceLimits limits,
    const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    if (!policy.logistics_rules || profile.save_budget.storage != ArchiveStorage::autonomy)
        return Status::profile_incompatible;
    try {
        if (!i6::descriptor(rules)) return Status::profile_incompatible;
        auto candidate = std::make_unique<Root>();
        candidate->initiative_rules = std::make_shared<const initiative::Catalog>(rules);
        candidate->initiative_window = std::ranges::max(rules.rules, {}, &initiative::Rule::window).window;
        const auto data = candidate->decode(image, profile, limits, publication, catalog);
        auto block = candidate->rebuild(policy, lineage, data, root ? &root->block() : nullptr);
        attach(*candidate, std::move(block));
        if (root && root->seal) return Status::profile_incompatible;
        root.swap(candidate);
        return Status::success;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}

Status Campaign::enable_adaptation(View original, const typed::Profile &profile, const Policy &policy,
    const initiative::Catalog &rules, Lineage lineage, View manifest, Migration &report, PersistenceLimits limits,
    const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    if (!policy.logistics_rules || profile.save_budget.storage != ArchiveStorage::autonomy)
        return Status::profile_incompatible;
    try {
        if (original.size() < 12 || get(original, 8, 4) != i6::time_version) return Status::unsupported_version;
        Campaign copy;
        const auto status = copy.restore_initiative(original, profile, policy, rules, lineage, limits, publication, catalog);
        if (status != Status::success) return status;
        auto block = std::make_shared<Block>(copy.root->block());
        auto descriptor = std::make_shared<Bytes>(*block->descriptor);
        describe_adaptation(*descriptor, manifest, copy.last_agenda_id());
        block->bytes += descriptor->size() - block->descriptor->size();
        if (!block->fits(copy.root->state())) return Status::limit_exceeded;
        block->descriptor = std::move(descriptor);
        block->adaptation = std::make_shared<const Bytes>(manifest.begin(), manifest.end());
        block->adaptation_cut = copy.last_agenda_id();
        attach(*copy.root, std::move(block));
        const auto image = copy.serialize_once();
        if (image.empty()) return Status::limit_exceeded;
        const Migration comparison{original.size(), image.size(), copy.last_agenda_id(),
            HistoryPersistence::hash(original), HistoryPersistence::hash(image)};
        copy.root.reset();
        const auto result = restore_adaptation(image, profile, policy, rules, lineage, manifest,
            comparison.activation_id, limits, publication, catalog);
        if (result == Status::success) report = comparison;
        return result;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}

Status Campaign::restore_adaptation(View image, const typed::Profile &profile, const Policy &policy,
    const initiative::Catalog &rules, Lineage lineage, View manifest, U cut, PersistenceLimits limits,
    const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    if (!policy.logistics_rules || profile.save_budget.storage != ArchiveStorage::autonomy)
        return Status::profile_incompatible;
    try {
        if (manifest.empty() || !manifest.front() || manifest.size() > i7::max_manifest || !i6::descriptor(rules)) return Status::profile_incompatible;
        auto candidate = std::make_unique<Root>();
        candidate->initiative_rules = std::make_shared<const initiative::Catalog>(rules);
        candidate->adaptation = std::make_shared<const Bytes>(manifest.begin(), manifest.end());
        candidate->adaptation_cut = cut;
        candidate->initiative_window = std::ranges::max(rules.rules, {}, &initiative::Rule::window).window;
        const auto data = candidate->decode(image, profile, limits, publication, catalog);
        auto block = candidate->rebuild(policy, lineage, data, root ? &root->block() : nullptr);
        attach(*candidate, std::move(block));
        if (root && root->seal) return Status::profile_incompatible;
        root.swap(candidate);
        return Status::success;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}

Status Campaign::fork(Lineage lineage) {
    if (!root || root->seal || lineage == Lineage{} || root->block().lineage == lineage)
        return Status::profile_incompatible;
    try {
        auto session = std::make_shared<const int>(0);
        auto copy = std::make_shared<Block>(root->block());
        copy->lineage = lineage;
        attach(*root, copy);
        root->session.swap(session);
        root->timeline.delivery_epoch_ = root->session;
        return Status::success;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}
Status Campaign::migrate(View v7, const typed::Profile &profile, const Policy &p, Lineage lineage,
                         Migration &report, PersistenceLimits limits,
                         const typed::AdmissionCatalog *publication, const ContentCatalog *catalog) {
    try {
        if (v7.size() > std::min(limits.max_bytes, PersistenceLimits{}.max_bytes))
            return Status::limit_exceeded;
        Campaign copy;
        copy.root = std::make_unique<Root>();
        if (profile.save_budget.storage != ArchiveStorage::historical)
            return Status::profile_incompatible;
        const auto status = copy.root->load_core(v7, profile, limits, publication, catalog);
        if (status != Status::success)
            return status;
        auto block = copy.root->rebuild(p, lineage, {});
        attach(*copy.root, block);
        auto v8 = copy.capture().serialize();
        View embedded;
        require(!v8.empty() && std::ranges::equal(transcode(v8, embedded), v7));
        const Migration candidate{v7.size(), v8.size(), block->activation, HistoryPersistence::hash(v7),
                                  HistoryPersistence::hash(v8)};
        const auto result = restore(v8, profile, p, lineage, limits, publication, catalog);
        if (result == Status::success)
            report = candidate;
        return result;
    } catch (const Invalid &) {
        return Status::core_rejected;
    } catch (Status status) {
        return status;
    } catch (const std::bad_alloc &) {
        return Status::allocation_failure;
    }
}
} // namespace corerpg::psych
