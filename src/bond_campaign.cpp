#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include "psychology_internal.hpp"
#include <algorithm>
#include <set>

namespace corerpg::psych::detail {
using namespace bonds;
namespace i6 = corerpg::detail::i6;
using Status = CampaignArchiveStatus;
using Op = organization::Operation;
namespace {
void quota(bool ok) {
    if (!ok)
        throw Status::limit_exceeded;
}
template <class K, class V> V lookup(const Index<K, V>& index, K k) {
    const auto* value = index.get(k);
    return value ? *value : V{};
}
template <class K, class V>
void collect(const Index<std::pair<K, V>, bool>& index, K key, auto& out) {
    index.each_from({key, {}}, [&](const auto& pair, bool) {
        if (pair.first != key)
            return false;
        out.insert(pair.second);
        return true;
    });
}
HistoryHash identity(const Timeline& t, const Seal& seal, Bytes& buf) {
    // Bound the contiguous prefix buffer by the actual canonical records.
    // Count only after looking up each id, never reserve from an unchecked seal.
    U size{};
    for (U id = 1; id <= seal.migration.activation_id; ++id) {
        const auto* r = t.find(id);
        require(r != nullptr);
        size += corerpg::detail::request_size(r->request);
        if (!seal.pending.contains(id))
            size += corerpg::detail::agenda_receipt_size(true);
    }
    buf.clear();
    buf.reserve(size);
    for (U id = 1; id <= seal.migration.activation_id; ++id) {
        const auto* r = t.find(id);
        require(r != nullptr);
        corerpg::detail::append_identity(buf, *r, seal.pending.contains(id));
    }
    return HistoryPersistence::hash(buf);
}
HistoryHash identity(const Timeline& t, const Seal& seal) {
    Bytes buf(0);
    return identity(t, seal, buf);
}
void increment(Ledger& ledger, U id, Life life) {
    require(!ledger.lives.get(id));
    ledger.lives.put(id, life);
    if (life != Life::deceased)
        ledger.reserve(108, 1);
}
} // namespace
Bytes CoreVitalPolicy::binding() const {
    // Canonical suffix bound by the integrated adaptation descriptor or
    // the independent vital descriptor. No new agenda tag is used.
    Bytes out{'C','R','P','G','V','I','T',static_cast<std::uint8_t>(rules.empty() ? 1 : 2)};
    put(out, service.value(), 8);
    put(out, subsystem, 4);
    put(out, static_cast<U>(threshold), 8);
    if (!rules.empty()) {
        put(out, rules.size(), 4);
        for (const auto& rule : rules) {
            for (auto v : {rule.action, rule.principal, rule.authority, rule.provenance, rule.magnitude})
                put(out, v, 8);
            for (const auto* key : {&rule.debit, &rule.credit}) {
                put(out, key->size(), 4);
                out.insert(out.end(), key->begin(), key->end());
            }
            out.push_back(rule.subject_source ? 1 : 0);
            out.push_back(rule.cause);
        }
    }
    return out;
}
namespace {
bool bound(const CoreVitalPolicy& vital, View manifest) {
    if (!vital.service.is_valid() || (vital.rules.empty() && !vital.subsystem) ||
        (!vital.subsystem && vital.threshold) || vital.rules.size() > 32)
        return false;
    U previous{};
    unsigned causes{};
    for (const auto& r : vital.rules) {
        const auto key = [](const std::string& k) {
            return !k.empty() && k.size() <= 64 && std::ranges::all_of(k, [](unsigned char ch) {
                return ch >= 33 && ch <= 126;
            });
        };
        if (r.action <= previous || !r.principal || !r.authority || !r.provenance ||
            !r.magnitude || !key(r.debit) || !key(r.credit) || r.cause < 1 || r.cause > 3)
            return false;
        previous = r.action;
        causes |= 1U << r.cause;
    }
    if (!vital.rules.empty() && causes != 14U)
        return false;
    const auto suffix = vital.binding();
    return
           manifest.size() >= suffix.size() &&
           std::ranges::equal(manifest.last(suffix.size()), suffix);
}
bool manifest_matches(const CoreVitalPolicy* vital, View manifest) {
    constexpr std::array<std::uint8_t, 7> marker{'C','R','P','G','V','I','T'};
    const auto first = std::ranges::search(manifest, marker);
    if (!vital) return first.empty();
    if (first.empty() || !bound(*vital, manifest)) return false;
    const auto suffix = vital->binding();
    return static_cast<std::size_t>(first.begin() - manifest.begin()) == manifest.size() - suffix.size() &&
           std::ranges::search(first.end(), manifest.end(), marker.begin(), marker.end()).empty();
}
bool independent_config(const Config& cfg) {
    const auto& c = cfg.initiatives;
    return !cfg.policy.organization_rules && cfg.policy.production_manifest.empty() &&
           !cfg.policy.logistics_rules && !cfg.policy.autonomy_rules &&
           !c.version && c.manifest.empty() && c.rules.empty() && c.tasks.empty() &&
           c.methods.empty() && !c.player.is_valid();
}
} // namespace
bool bonds::supports_member(const CoreVitalPolicy& policy, const typed::detail::State& state,
                            EntityId subject) noexcept {
    if (policy.rules.empty())
        return true;
    const auto* person = state.entity(subject);
    const auto* service = state.entity(policy.service);
    if (!person || !service)
        return false;
    unsigned covered{};
    const auto& schema = state.profile.schema;
    for (const auto& rule : policy.rules) {
        const auto src = rule.subject_source ? person : service;
        const auto dst = rule.subject_source ? service : person;
        const typed::PropertyKey debit{src->type, typed::PropertyId{rule.debit}};
        const typed::PropertyKey credit{dst->type, typed::PropertyId{rule.credit}};
        const auto* a = schema.find_property(debit);
        const auto* b = schema.find_property(credit);
        if (!a || !b || a->presence != typed::Presence::required || b->presence != typed::Presence::required ||
            a->mutability != typed::Mutability::effect_mutable || b->mutability != typed::Mutability::effect_mutable)
            continue;
        const auto* av = std::get_if<typed::ScalarSpec>(&a->value);
        const auto* bv = std::get_if<typed::ScalarSpec>(&b->value);
        if (!av || !bv)
            continue;
        const bool compatible = std::visit([&](const auto& v) {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, typed::SignedSpec> || std::is_same_v<T, typed::UnsignedSpec> ||
                          std::is_same_v<T, typed::FixedSpec>) {
                const auto* other = std::get_if<T>(bv);
                if (!other || v.unit != other->unit)
                    return false;
                if constexpr (std::is_same_v<T, typed::FixedSpec>)
                    return v.scale == other->scale;
                return true;
            }
            return false;
        }, *av);
        if (!compatible)
            continue;
        if (std::ranges::any_of(schema.schema().conservation, [&](const auto& group) {
            return std::ranges::binary_search(group.members, debit) != std::ranges::binary_search(group.members, credit);
        }))
            continue;
        covered |= 1U << rule.cause;
    }
    return covered == 14U;
}

std::uint16_t Seal::ordinal(RelationKind kind) const noexcept {
    const auto it = std::ranges::lower_bound(modes, kind, {}, &Mode::kind);
    return it == modes.end() || it->kind != kind
               ? 0
               : static_cast<std::uint16_t>(1 + (it - modes.begin()));
}
bool Ledger::capable(U id) const noexcept {
    const auto* p = lives.get(id);
    return !p || *p == Life::active;
}
void Ledger::drop(U id) {
    const auto offer = lookup(offers, id);
    require(offer.actor != 0);
    proposals.erase({offer.key, id});
    invitations.erase({offer.key.low, id});
    invitations.erase({offer.key.high, id});
    expiry.erase({offer.end, id});
    offers.erase(id);
    release(149);
}
void Ledger::expire(U tick) {
    // Traverse the old immutable directory while deleting from the new one.
    const auto deadlines = expiry;
    deadlines.each_from({}, [&](auto k, bool) {
        if (k.first > tick)
            return false;
        drop(k.second);
        return true;
    });
}
void Ledger::insert(Key k, U id) {
    require(!live.get(k) && lives.get(k.low) && lives.get(k.high) &&
            *lives.get(k.low) != Life::deceased && *lives.get(k.high) != Life::deceased);
    live.put(k, id);
    intervals.put({k.low, k}, true);
    intervals.put({k.high, k}, true);
    reserve(id ? 149 : 140, 2);
}
void Ledger::expose(U actor, U grant, bool add) {
    auto entries = lookup(access, actor);
    if (add)
        entries.put(grant, true);
    else
        entries.erase(grant);
    access.put(actor, entries);
}
void Ledger::close(Key k, U id, Changes& delta) {
    const auto interval = *live.get(k);
    std::set<U> grants;
    collect(dependents, k, grants);
    for (auto grant : grants) {
        const auto dependent = lookup(permissions, grant);
        require(dependent.interval == interval);
        expose(dependent.grantee, grant, false);
        if (dependent.end > delta.tick) {
            invalid.put(grant, true);
            ++delta.events;
        }
        dependents.erase({k, grant});
    }
    previous.put(k, id);
    ends.put({k, interval}, id);
    live.erase(k);
    intervals.erase({k.low, k});
    intervals.erase({k.high, k});
    release(interval ? 149 : 140, 2);
    delta.removed.push_back(k);
    delta.effects += 2;
}
void Ledger::vote(const Timeline& t, const Seal& seal, const AgendaRequest& r, const Bond& b,
                  Changes& delta) {
    using enum Verb;
    const auto k = b.key;
    const auto actor = r.actor.value(), id = r.key.id;
    require(lives.get(k.low) && lives.get(k.high) && k.mode <= seal.modes.size() && capable(actor));
    const auto* basis = t.find(b.base);
    const auto* prior = i6::get<Bond>(basis);
    const auto* current = live.get(k);
    if (b.verb != correct && !(b.verb == notice && b.reason == 5))
        require(k.contains(actor));
    if (b.verb == offer || b.verb == open)
        require(capable(k.low) && capable(k.high));
    switch (b.verb) {
    case offer:
        require(!current && lookup(previous, k) == b.base &&
                seal.modes[k.mode - 1].terms == b.terms);
        offers.put(id, {k, actor, b.until});
        proposals.put({k, id}, true);
        invitations.put({k.low, id}, true);
        invitations.put({k.high, id}, true);
        expiry.put({b.until, id}, true);
        reserve(149);
        break;
    case no:
    case yes: {
        auto q = lookup(offers, b.base);
        require(q.key == k);
        auto& response = actor == k.low ? q.low : q.high;
        require(!response);
        if (b.verb == no)
            drop(b.base);
        else {
            response = id;
            offers.put(b.base, q);
        }
        break;
    }
    case revoke:
        require(prior && prior->key == k && basis->request.actor == r.actor &&
                (prior->verb == offer || prior->verb == yes));
        drop(prior->verb == offer ? b.base : prior->base);
        break;
    case open: {
        const auto q = lookup(offers, b.base);
        require(q.key == k && q.actor == actor && q.low == b.x && q.high == b.y && !current);
        std::set<U> used;
        collect(proposals, k, used);
        for (auto other : used)
            drop(other);
        insert(k, id);
        delta.added = k;
        delta.effects = 2;
        break;
    }
    case end:
        require(current && *current == b.interval);
        close(k, id, delta);
        break;
    case notice:
    case correct: {
        if (b.y) {
            const auto* seat = seats.get(b.y);
            require(seat && seat->key == k && seat->scope == b.x &&
                    (!seat->proven || seat->interval == b.interval));
        }
        if (b.verb == correct) {
            require(b.y <= seal.migration.activation_id && prior && prior->verb == notice &&
                    (prior->reason == 2 || prior->reason == 5) && prior->key == k &&
                    prior->interval == b.interval && prior->x == b.x && prior->y == b.y &&
                    !corrections.get({b.y, b.base}));
            corrections.put({b.y, b.base}, true);
            break;
        }
        if (b.reason == 4)
            require(current && !*current);
        if (b.reason == 1)
            require(prior && prior->verb == open && prior->key == k);
        if (b.reason == 2 || b.reason == 5) {
            require(lookup(ends, std::pair{k, b.interval}) == b.base);
            require(b.reason == 2 ? prior && prior->verb == end : i6::get<Fact>(basis) != nullptr);
        }
        const auto key = std::tuple{k, b.interval, b.base, b.x, b.y};
        require(!notices.get(key));
        notices.put(key, true);
        break;
    }
    }
}
void Ledger::reserve_source(U id, U amount) {
    require(amount && !source_reserves.get(id));
    source_reserves.put(id, amount);
    reserve(amount, 1);
}
void Ledger::spend_source(U id) {
    if (const auto* amount = source_reserves.get(id)) {
        release(*amount, 1);
        source_reserves.erase(id);
    }
}
U Root::source_reserve() const {
    U largest{};
    if (domain_vital())
        for (const auto& rule : seal->vital->rules)
            if (rule.cause == 1) {
                AgendaRequest request;
                AgendaTransfer op{};
                op.debit = rule.debit;
                op.credit = rule.credit;
                request.payload = std::move(op);
                largest = std::max(largest, corerpg::detail::request_size(request) + 36);
            }
    return largest;
}
bool Root::last_tick_safe() const noexcept {
    bool safe = true;
    if (domain_vital())
        ledger.lives.each([&](U id, Life life) {
            if (life == Life::deceased) return;
            const auto* op = ledger.vital_operations.get(id);
            const auto* proof = op ? timeline.find(op->id) : nullptr;
            if (!op || op->cause != 1 || !proof || !vital_origin(*proof))
                safe = false;
        });
    return safe;
}
void Ledger::start_vital(U subject, U id, std::uint8_t cause) {
    require(!vital_operations.get(subject));
    vital_operations.put(subject, {id, cause});
    // A reversible control must never spend a member's terminal reserve.
    if (cause != 1)
        reserve(108, 1);
}
void Ledger::finish_vital(U subject, U id) {
    const auto* op = vital_operations.get(subject);
    if (!op || (id && op->id != id))
        return;
    if (op->cause != 1)
        release(108, 1);
    vital_operations.erase(subject);
}
void Ledger::transition(const AgendaRequest& r, const Vital& f, Changes& delta) {
    const auto id = r.key.id;
    require(!sources.get(f.serial) && !lives.get(r.actor.value()));
    sources.put(f.serial, id);
    std::set<Key> affected;
    std::set<U> pending, documents;
    for (auto subject : f.subjects) {
        const auto* from = lives.get(subject);
        require(from && f.cause >= 1 && f.cause <= 3 &&
                typed::detail::valid_lifecycle_transition(
                    *from, Life(f.target()), typed::detail::LifecycleTransitionMode::protected_fact));
        lives.put(subject, Life(f.target()));
        ++delta.effects;
        if (f.cause != 1)
            continue;
        release(108, 1);
        spend_source(subject);
        collect(intervals, subject, affected);
        collect(invitations, subject, pending);
        collect(declarations, subject, documents);
    }
    for (auto k : affected)
        close(k, id, delta);
    delta.events += affected.size() + pending.size() + documents.size();
    for (auto proposal : pending) {
        const auto q = lookup(offers, proposal);
        delta.events += unsigned(q.low != 0) + unsigned(q.high != 0);
        drop(proposal);
    }
    for (auto claim : documents) {
        const auto d = lookup(claims, claim);
        declarations.erase({d.key.low, claim});
        declarations.erase({d.key.high, claim});
        claims.erase(claim);
        if (d.confirmation) {
            release(129);
            ++delta.events;
        }
    }
}
bool Root::fits_bonds(const Ledger& candidate, U used, U last, U revision) const {
    const auto limit = timeline.state_.agenda->entry_bytes;
    const auto max = limit / (i6::min_record_bytes + 36);
    return used <= limit && candidate.bytes <= limit - used && last <= max &&
           candidate.slots <= max - last && candidate.revisions <= UINT64_MAX - revision;
}
void Root::expire_bonds(U tick) {
    if (!seal)
        return;
    auto staged = ledger;
    staged.expire(tick);
    timeline.charged_bytes_ -= ledger.bytes - staged.bytes;
    ledger = std::move(staged);
}
Status Root::activate(Campaign& dest, View original, const Config& cfg, std::span<const Mode> modes,
                      std::shared_ptr<const Authority> authority, U generation,
                      std::shared_ptr<const Seal>& report) {
    return activate(dest, original, cfg, modes, std::move(authority), generation, report, nullptr);
}
Status Root::activate(Campaign& dest, View original, const Config& cfg, std::span<const Mode> modes,
                      std::shared_ptr<const Authority> authority, U generation,
                      std::shared_ptr<const Seal>& report, const CoreVitalPolicy* vital) {
    try {
        if (!authority || !authority->available(cfg.lineage) || !generation || (modes.empty() && !vital) ||
            !manifest_matches(vital, cfg.manifest) ||
            modes.size() > 32 ||
            (cfg.independent_vital ? (!vital || !modes.empty() || !independent_config(cfg)) :
                (!cfg.policy.autonomy_rules || !cfg.policy.organization_rules)) ||
            (dest.root && dest.root->seal))
            return Status::profile_incompatible;
        Campaign c;
        auto status = cfg.independent_vital ?
            c.restore(original, cfg.profile, cfg.policy, cfg.lineage, cfg.limits, cfg.publication, cfg.catalog) :
            c.restore_adaptation(original, cfg.profile, cfg.policy, cfg.initiatives,
                                           cfg.lineage, cfg.manifest, cfg.adaptation_cut,
                                           cfg.limits, cfg.publication, cfg.catalog);
        if (status != Status::success)
            return status;
        // CRPGDEV seals freeze the prefix until activation. Reject a cut
        // requiring work that the prefix cannot perform, before minting the
        // seal or swapping either destination or report. P01-only is unchanged.
        if (vital) {
            const auto profiles = development::bound_profiles(cfg.manifest, vital->binding().size());
            if (!profiles.empty() && !c.root->development_activation_cut(profiles, *authority))
                return Status::profile_incompatible;
        }
        // These three encodings have disjoint lifetimes. Keep the validated
        // source untouched and recycle the comparison buffer for the prefix
        // and migration. Inherited pairs can still require a larger frame.
        Bytes scratch(0);
        const auto annex_header = 58 + 24 * modes.size();
        if (original.size() <= archive_ceilings(ArchiveStorage::autonomy).root_bytes - annex_header)
            scratch.reserve(original.size() + annex_header);
        scratch = c.serialize_once(&scratch);
        require(std::ranges::equal(original, scratch));
        auto& root = *c.root;
        auto s = std::make_shared<Seal>();
        s->independent_vital = cfg.independent_vital;
        if (cfg.independent_vital) {
            require(cfg.adaptation_cut == c.last_agenda_id());
            s->vital_manifest.assign(cfg.manifest.begin(), cfg.manifest.end());
        }
        s->authority = std::move(authority);
        s->lineage = cfg.lineage;
        s->generation = generation;
        s->tick = c.now();
        s->revision = c.revision();
        s->entities = root.world.entity_count();
        s->terminals = root.timeline.event_ids_.size();
        s->migration = {
            original.size(), 0, c.last_agenda_id(), HistoryPersistence::hash(original), {}};
        for (const auto& row : root.timeline.pending_)
            s->pending.insert(row.first);
        s->prefix = identity(root.timeline, *s, scratch);
        s->descriptor = HistoryPersistence::hash(*root.block().descriptor);
        for (auto m : modes) {
            require(m.kind.is_valid() && m.version && m.action && m.terms &&
                    (s->modes.empty() || s->modes.back().kind < m.kind) &&
                    std::ranges::find(s->modes, m.action, &Mode::action) == s->modes.end());
            const auto& catalog = cfg.policy.autonomy_rules->catalog;
            const auto row = std::ranges::find(catalog, m.action, &autonomy::Rule::action);
            require(row != catalog.end() && row->version == m.version);
            s->modes.push_back(m);
        }
        const auto& t = root.timeline;
        auto available = t.state_.agenda->entry_bytes - t.charged_bytes_ - t.reserved_crossings_;
        for (const auto& e : root.state().entities) {
            if (!s->authority->member(e.id, e.type))
                continue;
            if (e.lifecycle != Life::deceased) {
                if (vital)
                    require(supports_member(*vital, root.state(), e.id));
                quota(available >= 108);
                available -= 108;
            }
            s->members.emplace_back(e.id.value(), e.lifecycle);
        }
        if (vital) {
            s->vital = *vital;
            const auto* service = root.state().entity(vital->service);
            require(service && service->lifecycle == Life::active &&
                    !s->authority->member(service->id, service->type));
            for (std::uint32_t slot = 0; slot < t.state_.anchors.size(); ++slot) {
                const auto& anchor = t.state_.anchors[slot];
                const auto& row = anchor.definition;
                if (row.identity.subsystem != vital->subsystem)
                    continue;
                const auto* person = root.state().entity(row.identity.owner);
                const auto& rule = row.rule;
                const auto due = t.temporal_frontier(row.identity);
                require(person && person->lifecycle != Life::deceased &&
                        s->authority->member(person->id, person->type) &&
                        anchor.generation == 1 && !anchor.cause && !anchor.sides &&
                        row.dependencies == TemporalDependencies{} && rule.enabled &&
                        rule.version == 1 && rule.rate > 0 && rule.threshold_count == 1 &&
                        rule.thresholds[0] == vital->threshold &&
                        due && *due > c.now() && *due < UINT64_MAX - 1);
                s->vital_anchors.emplace_back(slot, anchor);
            }
            // V1 has only the initial immutable clocks. V2 also supplies
            // authentic domain origins for later members.
            const auto living = std::ranges::count_if(s->members, [](const auto& member) {
                return member.second != Life::deceased;
            });
            if (vital->rules.empty())
                require(living > 0 && s->vital_anchors.size() == static_cast<std::size_t>(living));
            for (const auto& rule : vital->rules)
                require(!std::ranges::binary_search(cfg.policy.descriptor.kinds, rule.action) &&
                        (!cfg.policy.autonomy_rules || std::ranges::find(cfg.policy.autonomy_rules->catalog, rule.action,
                                          &autonomy::Rule::action) == cfg.policy.autonomy_rules->catalog.end()));
            for (const auto& [id, pending] : t.pending_) {
                if (const auto* op = transfer(pending.request))
                    require(std::ranges::find(vital->rules, op->action_kind, &VitalRule::action) == vital->rules.end());
                (void)id;
                if (const auto* edit = std::get_if<AgendaTemporalChange>(&pending.request.payload))
                    require(edit->identity.subsystem != vital->subsystem);
            }
        }
        const auto typed = archive_ceilings(ArchiveStorage::autonomy).typed_bytes;
        const auto cost = typed::detail::encoded_state_size(root.state()) + root.block().charge() +
                          annex_header;
        quota(cost <= typed);
        const auto limit = std::min(
            {(typed - cost) / 18, available / 140, cfg.limits.max_relations / 2, U{UINT32_MAX}});
        for (const auto& e : root.world.relations()) {
            const auto ordinal = s->ordinal(e.kind);
            if (!ordinal)
                continue;
            require(e.source != e.target && root.world.has_relation({e.target, e.kind, e.source}));
            if (e.source < e.target) {
                quota(s->inherited.size() < limit);
                s->inherited.push_back({ordinal, e.source.value(), e.target.value()});
            }
        }
        std::ranges::sort(s->inherited);
        auto& out = s->annex;
        put(out, 2, 4);
        put(out, c.last_agenda_id(), 8);
        put(out, c.now(), 8);
        out.insert(out.end(), s->migration.source.begin(), s->migration.source.end());
        put(out, modes.size(), 2);
        put(out, s->inherited.size(), 4);
        for (auto m : modes) {
            put(out, m.kind.value(), 8);
            put(out, m.version, 4);
            put(out, m.action, 8);
            put(out, m.terms, 4);
        }
        for (auto k : s->inherited) {
            put(out, k.mode, 2);
            put(out, k.low, 8);
            put(out, k.high, 8);
        }
        auto b = std::make_shared<Block>(root.block());
        auto descriptor = std::make_shared<Bytes>(*b->descriptor);
        if (cfg.independent_vital) {
            describe_vital_manifest(*descriptor, cfg.manifest, cfg.adaptation_cut);
            s->descriptor = HistoryPersistence::hash(*descriptor);
            root.timeline.state_.independent_vital = true;
            b->independent_vital = true;
        }
        descriptor->insert(descriptor->end(), out.begin(), out.end());
        b->descriptor = descriptor;
        b->bytes += descriptor->size() - root.block().descriptor->size();
        b->bonded = true;
        quota(b->fits(root.state()));
        Campaign::attach(root, std::move(b));
        const auto bytes = c.serialize_once(&scratch);
        quota(!bytes.empty());
        s->migration.target_size = bytes.size();
        s->migration.target = HistoryPersistence::hash(bytes);
        c.root.reset();
        status = restore_bonds(dest, bytes, cfg, s);
        if (status == Status::success)
            report = std::move(s);
        return status;
    } catch (Status status) {
        return status;
    } catch (const Invalid&) {
        return Status::core_rejected;
    } catch (const std::bad_alloc&) {
        return Status::allocation_failure;
    }
}
HistoryHash Root::extend_origin(const HistoryHash& previous, const AgendaRecord& event) {
    // Domain-separated rolling attestation: the entire exact authorized
    // request and committed receipt, in actual terminal publication order.
    Bytes bytes{'V','I','T','-','O','R','I','G','I','N','-','2'};
    bytes.insert(bytes.end(), previous.begin(), previous.end());
    bytes.reserve(bytes.size() + corerpg::detail::request_size(event.request) + 36);
    corerpg::detail::append_identity(bytes, event, false);
    return HistoryPersistence::hash(bytes);
}
std::shared_ptr<const Seal> Root::checkpoint(const Campaign& c, Bytes& image) {
    if (!c.root || !c.root->seal || !c.root->seal->authority->available(c.root->seal->lineage))
        return {};
    try {
        auto bytes = c.serialize_once();
        if (bytes.empty()) return {};
        auto trusted = std::make_shared<Seal>(*c.root->seal);
        if (c.root->development_state) {
            trusted->development_checkpoint = HistoryPersistence::hash(bytes);
            trusted->development_admission = HistoryPersistence::hash(development::admissions(*c.root->development_state));
        }
        if (c.root->domain_vital()) {
            trusted->checkpoint = HistoryPersistence::hash(bytes);
            trusted->committed_origins = c.root->committed_origins;
            trusted->admissions = c.root->admission_cuts;
            trusted->direct_origins = c.root->direct_origins;
        }
        image.swap(bytes);
        return trusted;
    } catch (const std::bad_alloc&) {
        return {};
    }
}
Status Root::restore_bonds(Campaign& dest, View image, const Config& cfg,
                           std::shared_ptr<const Seal> trusted) {
    try {
        if (!trusted || !trusted->authority || !trusted->authority->available(cfg.lineage) ||
            trusted->lineage != cfg.lineage || trusted->independent_vital != cfg.independent_vital ||
            !manifest_matches(trusted->vital ? &*trusted->vital : nullptr, cfg.manifest) ||
            (cfg.independent_vital ? (!trusted->vital || !independent_config(cfg) ||
                !trusted->modes.empty() || cfg.adaptation_cut != trusted->migration.activation_id ||
                !std::ranges::equal(trusted->vital_manifest, cfg.manifest)) : !i6::descriptor(cfg.initiatives)) ||
            (dest.root && dest.root->seal && (dest.root->seal->annex != trusted->annex ||
                dest.root->seal->descriptor != trusted->descriptor ||
                dest.root->seal->vital != trusted->vital ||
                dest.root->seal->independent_vital != trusted->independent_vital)))
            return Status::profile_incompatible;
        if (trusted->vital && !trusted->vital->rules.empty()) {
            // Validate against independent custody before interpreting any
            // reconstructed source, world state or receipt as authoritative.
            if (image.size() > cfg.limits.max_bytes ||
                HistoryPersistence::hash(image) != trusted->checkpoint.value_or(trusted->migration.target))
                return Status::core_rejected;
        }
        std::optional<development::Image> dev;
        if (trusted->development_checkpoint) {
            if (!trusted->vital || image.size() > cfg.limits.max_bytes ||
                HistoryPersistence::hash(image) != *trusted->development_checkpoint)
                return Status::core_rejected;
            dev = development::unpack(image, std::min(cfg.limits.max_bytes, archive_ceilings(cfg.profile.save_budget.storage).root_bytes));
            if (!dev || !trusted->development_admission ||
                HistoryPersistence::hash(development::admissions(dev->state)) != *trusted->development_admission)
                return Status::core_rejected;
            image = dev->inner;
        } else {
            if (trusted->development_admission || development::wrapped(image) || (dest.root && dest.root->development_state)) return Status::profile_incompatible;
            if (trusted->vital && development::bound_manifest(cfg.manifest,trusted->vital->binding().size()) &&
                HistoryPersistence::hash(image) != trusted->migration.target) return Status::core_rejected;
        }
        Campaign copy;
        copy.root = std::make_unique<Root>();
        auto& r = *copy.root;
        if (dev) {
            r.timeline.state_.development_charge = dev->charge;
            r.timeline.state_.development_frozen = dev->frozen;
        }
        r.seal = std::move(trusted);
        r.admission_cuts = r.seal->admissions;
        r.direct_origins = r.seal->direct_origins;
        require(std::ranges::is_sorted(r.direct_origins) &&
                std::adjacent_find(r.direct_origins.begin(), r.direct_origins.end()) == r.direct_origins.end());
        if (!cfg.independent_vital) {
            r.initiative_rules = std::make_shared<const initiative::Catalog>(cfg.initiatives);
            r.adaptation = std::make_shared<const Bytes>(cfg.manifest.begin(), cfg.manifest.end());
            r.adaptation_cut = cfg.adaptation_cut;
            r.initiative_window =
                std::ranges::max(cfg.initiatives.rules, {}, &initiative::Rule::window).window;
        }
        auto data = r.decode(image, cfg.profile, cfg.limits, cfg.publication, cfg.catalog);
        // Temporary replay context, indexed by post-seal terminal ordinal.
        // Pointers borrow the immutable journal during this restore only.
        std::vector<const AgendaRecord*> vital_prefixes;
        if (dev) {
            require(r.seal->terminals <= r.timeline.event_ids_.size());
            vital_prefixes.reserve(r.timeline.event_ids_.size() - r.seal->terminals + 1);
        }
        auto b = r.rebuild(cfg.policy, cfg.lineage, data, dest.root ? &dest.root->block() : nullptr,
                           dev ? &vital_prefixes : nullptr);
        r.verify_bond_image(*b, image);
        Campaign::attach(r, std::move(b));
        if (dev) {
            require(r.restore_development(dev->state, vital_prefixes));
            r.development_state = std::make_unique<development::State>(std::move(dev->state));
            // A paused H1 control can own the last exact tick of its
            // dying subject. No other live coordinate may lose its margin.
            require(r.development_allows_frontier(r.development_state.get(), r.timeline.now(), r.vital_pending()));
            // At the last source tick a later priority is legal only if
            // an already confirmed source can advance the frontier.
            const auto& frontier = r.timeline.state_.frontier;
            if (frontier && frontier->due == r.timeline.now() && r.development_state->blocks_late_key(*frontier))
                require(r.vital_pending());
            // Even before its due tick, an authenticated origin must remain reachable.
            std::size_t cursor = r.seal->terminals;
            while (const auto* proof = r.vital_pending_at(cursor, r.timeline.event_ids_.size())) {
                const auto origin = r.vital_origin(*proof);
                require(origin && r.development_allows_origin(proof->request.key.due, origin->subject, origin->cause == 1));
                ++cursor;
            }
        } else {
            const auto profiles = r.seal->vital ?
                development::bound_profiles(cfg.manifest, r.seal->vital->binding().size()) :
                std::vector<development::Profile>{};
            r.development_pending = !profiles.empty();
            // Older callers may have sealed an incompatible prefix. Even
            // authenticated custody cannot make it a completable activation.
            require(!r.development_pending || r.development_activation_cut(profiles, *r.seal->authority));
        }
        require(r.seal->authority->available(cfg.lineage));
        dest.root.swap(copy.root);
        return Status::success;
    } catch (Status status) {
        return status;
    } catch (const Invalid&) {
        return Status::core_rejected;
    } catch (const std::bad_alloc&) {
        return Status::allocation_failure;
    }
}
bool Root::vital_reserved(TemporalIdentity key) const noexcept {
    return seal && seal->vital && seal->vital->subsystem && key.subsystem == seal->vital->subsystem;
}
void Root::verify_vital_anchors() const {
    if (!seal->vital)
        return;
    const auto* service = state().entity(seal->vital->service);
    require(service && service->lifecycle == Life::active &&
            !seal->authority->member(service->id, service->type));
    std::size_t found = 0;
    for (std::uint32_t slot = 0; slot < timeline.state_.anchors.size(); ++slot) {
        auto actual = timeline.state_.anchors[slot];
        if (!vital_reserved(actual.definition.identity))
            continue;
        require(found < seal->vital_anchors.size());
        const auto& [expected_slot, expected] = seal->vital_anchors[found++];
        actual.sides = expected.sides;
        require(slot == expected_slot && actual == expected);
    }
    require(found == seal->vital_anchors.size());
    for (const auto& [id, pending] : timeline.pending_) {
        (void)id;
        if (const auto* edit = std::get_if<AgendaTemporalChange>(&pending.request.payload))
            require(!vital_reserved(edit->identity));
    }
}
bool Root::vital_crossing(const AgendaRecord& event) const noexcept {
    if (!seal || !seal->vital || !seal->vital->subsystem || event.receipt.state != TimedState::accepted ||
        event.request.key.id <= seal->migration.activation_id || event.request.key.due == UINT64_MAX)
        return false;
    const auto* wake = std::get_if<AgendaTemporalCrossing>(&event.request.payload);
    if (!wake || wake->subsystem != seal->vital->subsystem || !wake->rising ||
        wake->threshold != seal->vital->threshold || wake->generation != 1)
        return false;
    const auto where = std::ranges::lower_bound(seal->vital_anchors, wake->slot, {},
        &std::pair<std::uint32_t, TemporalAnchor>::first);
    return where != seal->vital_anchors.end() && where->first == wake->slot &&
           where->second.definition.identity.owner == event.request.actor;
}
bool Root::vital_kind(U kind) const noexcept {
    return seal && seal->vital &&
        std::ranges::find(seal->vital->rules, kind, &VitalRule::action) != seal->vital->rules.end();
}
bool Root::vital_action(const AgendaRequest& r) const noexcept {
    if (!seal || r.key.id <= seal->migration.activation_id)
        return false;
    const auto* op = std::get_if<AgendaTransfer>(&r.payload);
    return op && vital_kind(op->action_kind);
}
std::optional<VitalOrigin> Root::vital_intent(const AgendaRequest& r) const noexcept {
    if (!vital_action(r) || r.actor != seal->vital->service || r.key.due == UINT64_MAX ||
        (r.lifecycle && (r.lifecycle->attempt || !r.lifecycle->recipients.empty())))
        return {};
    const auto& op = std::get<AgendaTransfer>(r.payload);
    const auto& rules = seal->vital->rules;
    const auto rule = std::ranges::find(rules, op.action_kind, &VitalRule::action);
    const auto subject = rule->subject_source ? op.source : op.target;
    if (op.principal != rule->principal || op.authority != rule->authority ||
        op.provenance != rule->provenance || op.magnitude != rule->magnitude ||
        op.debit != rule->debit || op.credit != rule->credit || op.read_dependency.is_valid() ||
        (rule->subject_source ? op.target : op.source) != r.actor ||
        !ledger.lives.get(subject.value()))
        return {};
    return VitalOrigin{static_cast<U>(rule - rules.begin()) + 2, subject, rule->cause};
}
std::optional<VitalOrigin> Root::vital_origin(const AgendaRecord& event) const noexcept {
    if (vital_crossing(event))
        return VitalOrigin{1, event.request.actor, 1};
    if (event.receipt.state != TimedState::accepted ||
        event.receipt.typed_status != typed::StateStatus::ok ||
        event.receipt.revision_after <= event.receipt.revision_before ||
        event.receipt.revision_after - event.receipt.revision_before != 1)
        return {};
    return vital_intent(event.request);
}
bool Root::vital_eligible(const VitalOrigin& origin) const noexcept {
    const auto* life = ledger.lives.get(origin.subject.value());
    return life && typed::detail::valid_lifecycle_transition(
        *life, origin.target(), typed::detail::LifecycleTransitionMode::protected_fact);
}
const AgendaRecord* Root::vital_pending_at(std::size_t& pos, std::size_t end) const noexcept {
    if (!seal || !seal->vital)
        return nullptr;
    pos = std::max<std::size_t>(pos, seal->terminals);
    while (pos < end) {
        const auto* proof = timeline.find(timeline.event_ids_[pos]);
        if (const auto origin = vital_origin(*proof); origin &&
            !ledger.sources.get(proof->request.key.id) && vital_eligible(*origin))
            return proof;
        ++pos;
    }
    return nullptr;
}
const AgendaRecord* Root::vital_pending() const noexcept {
    return vital_pending_at(vital_cursor, timeline.event_ids_.size());
}
bool Root::vital_due() const noexcept {
    const auto* proof = vital_pending();
    return proof && proof->request.key.due + 1 <= timeline.now();
}
bool Root::verifies_vital(AgendaKey key, EntityId actor, const Vital& fact, bool historical) const noexcept {
    if (!seal->vital)
        return seal->authority->verifies(seal->lineage, key, actor, fact, historical);
    if (actor != seal->vital->service || fact.subjects.size() != 1 ||
        fact.serial != fact.evidence || key.id <= fact.evidence)
        return false;
    const auto* proof = timeline.find(fact.evidence);
    const auto origin = proof ? vital_origin(*proof) : std::nullopt;
    return origin && fact.cause == origin->cause && fact.authority == origin->ordinal &&
           key.due == proof->request.key.due + 1 && key.priority == AgendaClass::control &&
           fact.subjects[0] == origin->subject.value();
}
void Root::seed_bonds() {
    require(timeline.now() >= seal->tick && timeline.last_id_ >= seal->migration.activation_id &&
            seal->entities <= world.entity_count() &&
            seal->terminals <= timeline.event_ids_.size() &&
            identity(timeline, *seal) == seal->prefix);
    verify_vital_anchors();
    const auto source = source_reserve();
    for (const auto& [id, life] : seal->members) {
        increment(ledger, id, life);
        if (source && life != Life::deceased)
            ledger.reserve_source(id, source);
    }
    for (const auto& e : state().entities) {
        const auto person = seal->authority->member(e.id, e.type);
        if (e.id.value() <= seal->entities)
            require(person == bool(ledger.lives.get(e.id.value())));
        else if (person) {
            require(!seal->vital || (!seal->vital->rules.empty() && supports_member(*seal->vital, state(), e.id)));
            if (!domain_vital())
                increment(ledger, e.id.value(), Life::active);
        }
    }
    for (auto k : seal->inherited)
        ledger.insert(k, 0);
}
void Root::verify_bonds() const {
    U count{};
    for (const auto& r : world.relations()) {
        const auto mode = seal->ordinal(r.kind);
        if (!mode)
            continue;
        const auto [low, high] = std::minmax(r.source, r.target);
        require(ledger.live.get({mode, low.value(), high.value()}));
        ++count;
    }
    ledger.live.each([&](Key, U) {
        require(count >= 2);
        count -= 2;
    });
    require(!count);
    ledger.lives.each([&](U id, Life status) {
        const auto* e = state().entity(EntityId{id});
        require(e && e->lifecycle == status);
    });
    for (const auto& e : state().entities)
        require(seal->authority->member(e.id, e.type) == bool(ledger.lives.get(e.id.value())));
    require(!domain_vital() || last_tick_safe() ||
        (timeline.now() < UINT64_MAX &&
         (!timeline.state_.frontier || timeline.state_.frontier->due < UINT64_MAX - 1 ||
          timeline.state_.frontier->priority <= AgendaClass::autonomous)));
    require(!ledger.slots || !timeline.state_.frontier ||
            timeline.state_.frontier->due < UINT64_MAX ||
            timeline.state_.frontier->priority == AgendaClass::control);
    quota(fits_bonds(ledger, timeline.charged_bytes_ - ledger.bytes + timeline.reserved_crossings_,
                     timeline.last_id_, world.revision()));
}
} // namespace corerpg::psych::detail

namespace corerpg::psych::detail {
bool Root::registry(Ledger& l, const Block& b, const AgendaRequest& r, bool inherited,
                    bool historical) const {
    if (!seal->authority->organization_allowed(seal->lineage, r, historical))
        return false;
    const auto& a = std::get<organization::Payload>(r.payload).act();
    const auto mode = seal->ordinal(b.policy->organization_rules->relationship);
    if (a.operation == Op::delegate)
        l.expose(a.subject.value(), r.key.id, true);
    if (!inherited && a.operation == Op::delegate) {
        auto dep = seal->authority->dependency(r.actor, a);
        if (a.grant) {
            if (l.invalid.get(a.grant))
                return false;
            if (const auto* parent = l.permissions.get(a.grant)) {
                if (dep && *dep != parent->key)
                    return false;
                dep = parent->key;
            }
        }
        if (dep) {
            // A queued request cannot acquire a basis opened after admission,
            // or opt in to an interval on behalf of a legacy queue entry.
            if (r.key.id <= seal->migration.activation_id)
                return false;
            const auto* live = l.live.get(*dep);
            if (!live || *live >= r.key.id || !l.capable(dep->low) || !l.capable(dep->high))
                return false;
            l.permissions.put(r.key.id, {*dep, *live, a.window.end, a.subject.value()});
            l.dependents.put({*dep, r.key.id}, true);
        }
    }
    if (a.operation == Op::revoke) {
        const auto* prior = timeline.find(a.basis);
        const auto* grant =
            prior ? std::get_if<organization::Payload>(&prior->request.payload) : nullptr;
        if (!grant || grant->act().operation != Op::delegate)
            return false;
        l.expose(grant->act().subject.value(), a.basis, false);
        if (const auto* permission = l.permissions.get(a.basis))
            l.dependents.erase({permission->key, a.basis});
    }
    if (!mode)
        return true;
    const auto actor = r.actor.value(), id = r.key.id, scope = a.scope.value();
    if (!inherited && !l.capable(actor))
        return false;
    if (a.operation != Op::declare_relationship && a.operation != Op::consent &&
        a.operation != Op::register_relationship && a.operation != Op::end_registration)
        return true;
    const Bond* link = nullptr;
    for (auto edge : r.causes) {
        if (inherited || edge.kind != CauseKind::association)
            continue;
        const auto* record = timeline.find(edge.id);
        const auto* proof = i6::get<Bond>(record);
        if (link || !proof || proof->verb != Verb::notice || record->request.key >= r.key ||
            proof->x != scope)
            return false;
        link = proof;
    }
    const auto live = [&](const Document& d) {
        const auto* interval = l.live.get(d.key);
        return d.proven && interval && *interval == d.interval && l.capable(d.key.low) &&
               l.capable(d.key.high);
    };
    const auto publish = [&](const Document& d) {
        Item item{EntityId{d.key.low},
                  EntityId{d.key.high},
                  d.key.mode,
                  static_cast<std::uint8_t>(a.operation),
                  static_cast<std::uint8_t>(a.operation == Op::consent ? a.value : 0),
                  {},
                  r.key.due};
        if (link && link->base)
            item.effective = timeline.find(link->base)->request.key.due;
        l.record(Plane::registry, d.scope, item);
    };
    if (a.operation == Op::declare_relationship) {
        const auto peer = a.subject.value();
        const Key key{mode, std::min(actor, peer), std::max(actor, peer)};
        const Document d{key, link ? link->interval : 0, 0, scope, !inherited};
        if (!inherited && (id <= seal->migration.activation_id || !link || link->key != key ||
                           (link->reason != 1 && link->reason != 4) || !live(d)))
            return false;
        publish(d);
        l.claims.put(id, d);
        l.declarations.put({actor, id}, true);
        l.declarations.put({peer, id}, true);
    } else if (a.operation == Op::end_registration) {
        const auto* d = l.seats.get(a.basis);
        if (!d || (link && (!d->proven || link->key != d->key || link->interval != d->interval ||
                            link->y != a.basis || (link->reason != 2 && link->reason != 5))))
            return false;
        publish(*d);
        l.seats.erase(a.basis);
        l.release(129);
    } else {
        const auto* claim = l.claims.get(a.basis);
        if (!claim || link || claim->scope != scope)
            return false;
        auto d = *claim;
        publish(d);
        if (a.operation == Op::consent) {
            if (a.value == 1) {
                if (!inherited && (d.confirmation || !live(d)))
                    return false;
                if (!d.confirmation)
                    l.reserve(129);
                d.confirmation = id;
            } else {
                if (!inherited && !d.confirmation)
                    return false;
                if (d.confirmation)
                    l.release(129);
                d.confirmation = 0;
            }
            l.claims.put(a.basis, d);
        } else {
            if (!inherited && (!d.confirmation || !live(d)))
                return false;
            if (!d.confirmation)
                l.reserve(129);
            l.seats.put(id, d);
            l.claims.erase(a.basis);
            l.declarations.erase({d.key.low, a.basis});
            l.declarations.erase({d.key.high, a.basis});
        }
    }
    return true;
}
Changes Root::change(Ledger& l, const Block& b, const AgendaRequest& r, bool replay) const {
    const auto* ext = i6::extension(r);
    require(ext && r.key.id > seal->migration.activation_id && r.key.due >= seal->tick &&
            seal->authority->available(b.lineage));
    Changes result;
    result.tick = r.key.due;
    if (const auto* fact = std::get_if<Fact>(&ext->act)) {
        require(verifies_vital(r.key, r.actor, **fact, replay));
        if (seal->vital && !seal->vital->rules.empty()) {
            const auto subject = (*fact)->subjects.front();
            if ((*fact)->authority != 1) {
                const auto* op = l.vital_operations.get(subject);
                require(op && op->id == (*fact)->evidence && op->cause == (*fact)->cause);
            }
            l.finish_vital(subject, (*fact)->cause == 1 ? 0 : (*fact)->evidence);
        }
        l.transition(r, **fact, result);
    } else {
        const auto& value = std::get<Bond>(ext->act);
        require(seal->authority->permits(b.lineage, r.key, r.actor, value, replay));
        if (value.verb == Verb::correct)
            require(has_organization_authority(b, organization, r.actor, EntityId{value.x},
                                               organization::Permission::registry, 0, r.key.due));
        l.vote(timeline, *seal, r, value, result);
        Item item{EntityId{value.key.low},
                  EntityId{value.key.high},
                  value.key.mode,
                  static_cast<std::uint8_t>(value.verb),
                  value.reason,
                  {},
                  r.key.due};
        if (value.verb == Verb::notice || value.verb == Verb::correct) {
            if (value.base) {
                auto source = timeline.find(value.base);
                if (value.verb == Verb::correct)
                    source = timeline.find(i6::get<Bond>(source)->base);
                item.effective = source->request.key.due;
            }
            l.record(Plane::registry, value.x, item);
        } else {
            l.record(Plane::shared, value.key.low, item);
            l.record(Plane::shared, value.key.high, item);
        }
    }
    return result;
}

namespace {
// The projections are built once to reserve the exact work. Check each
// disappearing reference against the independent, accepted agenda row
// before publication. Projections are private even between tranches.
struct Reserved final : Prepared {
    std::vector<U> events = std::vector<U>(0);

    void plan(const Ledger& before, const Vital& v) {
        if (v.cause != 1)
            return;
        std::set<U> offers, declarations, votes, confirmations, permits;
        for (auto subject : v.subjects) {
            collect(before.invitations, subject, offers);
            collect(before.declarations, subject, declarations);
        }
        for (auto key : changes.removed)
            collect(before.dependents, key, permits);
        for (auto id : offers) {
            const auto& row = *before.offers.get(id);
            if (row.low)
                votes.insert(row.low);
            if (row.high)
                votes.insert(row.high);
        }
        for (auto id : declarations) {
            const auto vote = before.claims.get(id)->confirmation;
            if (vote)
                confirmations.insert(vote);
        }
        for (const auto& group : {&offers, &votes, &declarations, &confirmations})
            events.insert(events.end(), group->begin(), group->end());
        for (auto id : permits)
            if (before.permissions.get(id)->end > changes.tick)
                events.push_back(id);
        require(events.size() + changes.removed.size() == changes.events);
    }
    void verify(const Root& root, const Vital& v, U effect, U event,
                AgendaWorkBudget charged) const {
        const auto& before = root.ledger;
        for (U i = effect; i < effect + charged.effects; ++i) {
            if (i < v.subjects.size()) {
                const auto person = v.subjects[i];
                const auto* row = root.state().entity(EntityId{person});
                require(row && row->lifecycle == *before.lives.get(person) &&
                        *ledger.lives.get(person) == Life(v.target()));
            } else {
                const auto edge = i - v.subjects.size();
                const auto key = changes.removed.at(edge / 2);
                require(root.world.has_relation({EntityId{edge % 2 ? key.high : key.low},
                                                 root.seal->modes[key.mode - 1].kind,
                                                 EntityId{edge % 2 ? key.low : key.high}}));
            }
        }
        for (U i = event; i < event + charged.events; ++i) {
            if (i < changes.removed.size()) {
                const auto key = changes.removed[i];
                require(!ledger.live.get(key) &&
                        lookup(ledger.ends, std::pair{key, *before.live.get(key)}) ==
                            request.key.id);
                continue;
            }
            const auto id = events.at(i - changes.removed.size());
            const auto* row = root.timeline.find(id);
            require(row && row->receipt.state == TimedState::accepted &&
                    row->request.key < request.key);
            if (const auto* act = i6::get<Bond>(row)) {
                require(act->verb == Verb::yes || act->verb == Verb::offer);
                const U proposal = act->verb == Verb::yes ? act->base : id;
                const auto* q = before.offers.get(proposal);
                require(q && q->key == act->key && !ledger.offers.get(proposal) &&
                        (proposal == id || q->low == id || q->high == id));
            } else {
                const auto* payload = std::get_if<organization::Payload>(&row->request.payload);
                require(payload != nullptr);
                const auto& a = payload->act();
                if (a.operation == Op::delegate)
                    require(ledger.invalid.get(id));
                else {
                    require(a.operation == Op::consent || a.operation == Op::declare_relationship);
                    const U claim = a.operation == Op::consent ? a.basis : id;
                    const auto* d = before.claims.get(claim);
                    require(d && !ledger.claims.get(claim) &&
                            (claim == id || d->confirmation == id));
                }
            }
        }
    }
};
} // namespace

bonds::Result Root::commit(Campaign& c, AgendaKey key, EntityId actor,
                           const std::variant<Bond, Fact, organization::Act>& input,
                           AgendaWorkBudget budget, Preparation* progress, U notice) {
    return commit(c, key, actor, input, budget, progress, notice, false);
}
bonds::Result Root::commit(Campaign& c, AgendaKey key, EntityId actor,
                           const std::variant<Bond, Fact, organization::Act>& input,
                           AgendaWorkBudget budget, Preparation* progress, U notice, bool inspect_only) {
    using enum TimelineStatus;
    try {
        require(c.root && c.root->seal && !c.root->development_pending && key.priority == AgendaClass::control);
        auto& root = *c.root;
        auto& t = root.timeline;
        const auto& seal = *root.seal;
        require(seal.authority->available(seal.lineage));
        Preparation scratch;
        auto& p = progress ? *progress : scratch;
        const auto held = root.preparing.lock();
        if (held && held != p.held)
            return {authorization_required};
        const auto* fact = std::get_if<Fact>(&input);
        const auto* value = std::get_if<Bond>(&input);
        if (fact) {
            require(*fact && (*fact)->subjects.size() <= 65536);
            if (auto* existing = root.ledger.sources.get((*fact)->serial)) {
                if (key.id && key.id != *existing)
                    return {key_conflict};
                key.id = *existing;
            }
        }
        if (!key.id)
            key.id = t.last_id_ + 1;
        AgendaRecord record;
        auto& r = record.request;
        r.key = key;
        r.actor = actor;
        if (fact) {
            require(!notice && valid(*fact, r, root.world.entity_count()));
            const auto bytes = corerpg::detail::i7::body(*fact);
            // The caller must not keep a mutable alias to the stored subjects.
            r.payload = i6::PayloadAccess::make(std::make_shared<const Vital>(**fact), bytes);
        } else if (value) {
            require(!notice);
            associate(r, *value);
            const auto bytes = corerpg::detail::i7::body(*value);
            r.payload = i6::PayloadAccess::make(*value, bytes);
        } else {
            const auto& a = std::get<organization::Act>(input);
            require(a.operation == Op::declare_relationship || a.operation == Op::consent ||
                    a.operation == Op::register_relationship ||
                    a.operation == Op::end_registration);
            r.payload.emplace<organization::Payload>(a);
            if (notice)
                r.causes.push_back({notice, CauseKind::association});
        }
        if (held && !corerpg::detail::same_request(held->request, r))
            return {key_conflict};
        if (const auto* previous = t.find(key.id)) {
            if (!corerpg::detail::same_request(r, previous->request))
                return {key_conflict};
            require(previous->receipt.state == TimedState::accepted);
            if (fact)
                require(root.verifies_vital(key, actor, **fact, true));
            if (value)
                require(seal.authority->permits(seal.lineage, key, actor, *value, true));
            if (!fact && !value)
                require(seal.authority->organization_allowed(seal.lineage, r, true));
            return {no_change, key.id, previous->receipt};
        }
        require(key.id == t.last_id_ + 1 && key.due == t.now() && !root.current() &&
                !t.advancing_ && (!t.state_.frontier || key > *t.state_.frontier) &&
                (t.queue_.empty() || key < t.queue_.front()) &&
                corerpg::detail::request_valid(r, root.world.entity_count(), true, true, true, true,
                                               true, t.state_.organizations, t.state_.production, t.state_.logistics,
                                               bool(root.initiative_rules), t.state_.independent_vital));
        if (const auto* proof = root.vital_pending();
            proof && proof->request.key.due + 1 <= key.due)
            require(fact && (*fact)->evidence == proof->request.key.id);
        for (auto edge : r.causes) {
            const auto* cause = t.find(edge.id);
            require(cause && cause->receipt.state == TimedState::accepted &&
                    cause->request.key < key);
        }
        if (!held && !budget.actions)
            return {action_limit};
        auto l = held ? held->ledger : root.ledger;
        auto org = root.organization;
        Changes changed;
        if (held) {
            require((fact && root.verifies_vital(key, actor, **fact, false)) ||
                    (value && seal.authority->permits(seal.lineage, key, actor, *value, false)));
        } else if (value || fact) {
            l.expire(key.due);
            changed = root.change(l, root.block(), r, false);
        } else {
            const auto accepted = root.prepare_organization(root.block(), org, l, r, {}, false, &c);
            require(accepted && !*accepted);
        }
        const auto& delta = held ? held->changes : changed;
        const auto charge = corerpg::detail::request_size(r) + 36;
        const auto used = t.charged_bytes_ - root.ledger.bytes + charge;
        const auto rev = c.revision();
        quota(delta.effects <= UINT64_MAX - rev &&
              root.fits_bonds(l, used + t.reserved_crossings_, key.id, rev + delta.effects));
        record.receipt = {TimedState::accepted,
                          rev,
                          rev + delta.effects,
                          ActionRejection::none,
                          typed::StateStatus::ok,
                          {},
                          0};
        // The direct terminal route may validate an earlier social
        // opportunity, but may not reserve or publish its effects.
        if (inspect_only) return {authorization_required};
        const auto fingerprint = record.fingerprint();
        if (!held || p.session.lock() != root.session || p.last != t.last_id_ ||
            p.tick != t.now() || p.revision != rev || p.request != fingerprint) {
            require(!held);
            p = {};
            p.session = root.session;
            p.last = t.last_id_;
            p.tick = t.now();
            p.revision = rev;
            p.request = fingerprint;
        }
        // Pin the exact prepared prefix while reserving the logical work.
        // Destroying the dispatcher token abandons it. Neither the copy nor
        // the exclusion is durable, so recovery always restarts at CURRENT.
        if (progress && (fact || value) && !held &&
            (delta.effects > std::min<U>(64, budget.effects) ||
             delta.events > std::min<U>(64, budget.events))) {
            auto reservation = std::make_shared<Reserved>(Reserved{Prepared{r, l, delta}});
            if (fact)
                reservation->plan(root.ledger, **fact);
            p.held = std::move(reservation);
            root.preparing = p.held;
        }
        auto charged = AgendaWorkBudget{0, 0, 0, 0};
        if (!p.started) {
            if (!budget.actions)
                return {action_limit};
            charged.actions = 1;
            p.started = true;
        }
        charged.effects = std::min<U>({64, budget.effects, delta.effects - p.effects});
        if (p.effects + charged.effects == delta.effects)
            charged.events = std::min<U>({64, budget.events, delta.events - p.events});
        // Only this writer creates the lease above. An incoming lease was
        // matched by identity and exact request before reaching this point.
        if (fact && p.held)
            static_cast<const Reserved&>(*p.held).verify(root, **fact, p.effects, p.events,
                                                         charged);
        p.effects += charged.effects;
        p.events += charged.events;
        if (p.effects < delta.effects)
            return {effect_limit, 0, {}, charged};
        if (p.events < delta.events)
            return {event_limit, 0, {}, charged};

        std::optional<WorldState> candidate;
        if (delta.effects) {
            candidate.emplace(root.world);
            auto& w = *candidate;
            auto state = std::make_shared<State>(root.state());
            if (fact)
                for (auto subject : (*fact)->subjects) {
                    auto* entity =
                        const_cast<typed::detail::EntityRecord*>(state->entity(EntityId{subject}));
                    const auto* prior = root.ledger.lives.get(subject);
                    const auto target = Life((*fact)->target());
                    // Validate the actual world row against the trusted prefix
                    // even on the single-tranche route without a preparation token.
                    require(entity && prior && entity->lifecycle == *prior &&
                            typed::detail::valid_lifecycle_transition(
                                entity->lifecycle, target,
                                typed::detail::LifecycleTransitionMode::protected_fact));
                    entity->lifecycle = target;
                }
            auto& edges = w.relations_;
            const auto edit = [&](Key k, bool add) {
                for (auto a : {k.low, k.high}) {
                    EntityRelation edge{EntityId{a}, seal.modes[k.mode - 1].kind,
                                        EntityId{a == k.low ? k.high : k.low}};
                    auto pos = std::ranges::lower_bound(edges, edge);
                    const bool existing = pos != edges.end() && *pos == edge;
                    require(add != existing);
                    if (add)
                        edges.insert(pos, edge);
                    else
                        edges.erase(pos);
                }
            };
            for (auto k : delta.removed)
                edit(k, false);
            if (delta.added) {
                quota(t.state_.agenda->limits.max_relations - edges.size() >= 2);
                edit(*delta.added, true);
            }
            state->save_base_bytes -= 48 * delta.removed.size();
            if (delta.added)
                state->save_base_bytes += 48;
            quota(root.block().fits(*state));
            w.revision_ += delta.effects;
            w.typed_state_.publish(state);
            require(typed::detail::validate_complete(*state, w.entity_count()) ==
                    typed::StateStatus::ok);
            const auto status = state->domain_snapshot(typed::ValidationPhase::restore, w);
            if (status == typed::StateStatus::allocation_failure)
                return {allocation_failure};
            require(status == typed::StateStatus::ok);
        }
        decltype(t.terminal_) staged{std::less<U>{}};
        staged.try_emplace(key.id, record);
        const auto grow = [&](auto& storage, U need) {
            if (need <= storage.capacity())
                return;
            const auto max = t.state_.agenda->entry_bytes / (i6::min_record_bytes + 36);
            storage.reserve(std::max<U>(need, std::min<U>(max, storage.capacity() * 2 + 1)));
        };
        grow(t.heap_positions_, key.id);
        grow(t.event_ids_, t.required_event_ordinals(t.reserved_crossings_) + 1);
        require(seal.authority->available(seal.lineage));
        if (fact)
            require(root.verifies_vital(key, actor, **fact, false));
        if (value)
            require(seal.authority->permits(seal.lineage, key, actor, *value, false));
        if (!fact && !value)
            require(seal.authority->organization_allowed(seal.lineage, r, false));
        // No throwing operation below. The private control has no audience.
        t.terminal_.insert(staged.extract(staged.begin()));
        t.heap_positions_.push_back(Timeline::no_position);
        t.event_ids_.push_back(key.id);
        t.state_.frontier = key;
        ++t.state_.evolution->propagation.event;
        t.last_id_ = key.id;
        t.charged_bytes_ = used + l.bytes;
        if (candidate)
            root.world.swap_state(*candidate);
        root.ledger = std::move(l);
        root.organization = std::move(org);
        if (fact && (*fact)->cause == 1)
            for (const auto subject : (*fact)->subjects)
                root.development_death(EntityId{subject}, key.due, key.id);
        p = {};
        return {completed, key.id, record.receipt, charged};
    } catch (Status) {
        return {TimelineStatus::limit_exceeded};
    } catch (const Invalid&) {
        return {TimelineStatus::invalid_request};
    } catch (const std::bad_alloc&) {
        return {TimelineStatus::allocation_failure};
    }
}
} // namespace corerpg::psych::detail

namespace corerpg::psych::detail {
namespace {
bool opportunity(const AgendaRecord& e) {
    if (e.receipt.state != TimedState::accepted)
        return false;
    const auto* act = i6::get<Bond>(&e);
    return i6::get<i6::Proposal>(&e) ||
           (act && (act->verb == Verb::offer || act->verb == Verb::yes)) ||
           (transfer(e.request) && !audience(e.request).empty());
}
} // namespace
// A terminal I6 proposal is an opportunity to consider terms. The two
// decisions about those terms use separate personal projections. A response
// or role in the activity never counts as a vote. Only look at the adjacent
// control frontier, which is reconstructible from the executed prefix.
std::optional<AgendaKey> Root::social_boundary() const {
    if (!seal || seal->modes.empty() || current() || !preparing.expired())
        return {};
    const auto& ids = timeline.event_ids_;
    const auto& frontier = timeline.state_.frontier;
    std::optional<AgendaKey> earliest;
    for (auto i = ids.size(); i > seal->terminals; --i) {
        const auto& e = *timeline.find(ids[i - 1]);
        const auto due = e.request.key.due;
        if (due == UINT64_MAX || due + 1 < timeline.now())
            break;
        if (!opportunity(e))
            continue;
        const AgendaKey key{due + 1, AgendaClass::control, timeline.last_id_ + 1};
        if (!frontier || key > *frontier)
            earliest = key;
    }
    return earliest;
}
TimelineStatus Root::deliberate(Campaign& c, AgendaWorkBudget budget, TimelineResult& out) {
    return deliberate(c, budget, out, false);
}
TimelineStatus Root::deliberate(Campaign& c, AgendaWorkBudget budget, TimelineResult& out, bool inspect_only) {
    using enum TimelineStatus;
    const auto tick = c.now();
    const auto& ids = timeline.event_ids_;
    const auto& ai = *policy().autonomy_rules;
    const AgendaKey key{tick, AgendaClass::control, timeline.last_id_ + 1};
    auto start = ids.size();
    while (start > seal->terminals && timeline.find(ids[start - 1])->request.key.due >= tick - 1)
        --start;
    for (auto i = start; i < ids.size(); ++i) {
        const auto& e = *timeline.find(ids[i]);
        const auto& r = e.request;
        if (r.key.due != tick - 1 || !opportunity(e))
            continue;
        const auto actor = r.actor.value();
        const auto propose = [&](U person, U peer, Bond act, bool reconsidering) {
            const EntityId owner{person}, other{peer};
            if (player_controlled(owner) || !ledger.capable(person) || !ledger.lives.get(person) ||
                !ledger.lives.get(peer) || !block().row(owner))
                return no_change;
            const auto& m = seal->modes[act.key.mode - 1];
            const auto proc =
                std::ranges::find(ai.procedures, m.action, &autonomy::Procedure::action);
            if (proc == ai.procedures.end() || proc->contact == autonomy::Contact::individual ||
                !ai.consent)
                return no_change;
            if (out.decisions >= budget.decisions || out.processed >= budget.actions)
                return action_limit;
            auto view = c.project_decision(owner, proc->action, true);
            if (view.count != 1)
                return no_change;
            auto& option = view.candidates[0];
            // Project the same rule for each side of the bilateral decision.
            // A fixed destination from the activity is not a memory of the peer.
            const auto rule = std::ranges::find(ai.catalog, m.action, &autonomy::Rule::action);
            if (rule == ai.catalog.end())
                return no_change;
            if (rule->remembered_kind && rule->destination != other) {
                auto personal = *rule;
                personal.destination = other;
                const auto signals = memory_signals(*this, owner, personal);
                for (auto signal : {autonomy::Signal::memory, autonomy::Signal::experience}) {
                    const auto index = static_cast<std::size_t>(signal);
                    option.signals[index] = signals[index];
                }
            }
            if (reconsidering) {
                if (!seal->authority->reconsider(owner, other, option))
                    return no_change;
            } else {
                if (!ledger.capable(peer) || !autonomy::select(view.options(), tick).choice ||
                    !ai.permit(world, owner, option.key, tick))
                    return no_change;
                const auto initiator =
                    act.verb == Verb::yes ? EntityId{ledger.offers.get(act.base)->actor} : owner;
                if (!ai.consent(owner, initiator, proc->contact, option)) {
                    if (act.verb == Verb::yes && initiator != owner)
                        act.verb = Verb::no;
                    else if (act.verb == Verb::open || act.verb == Verb::yes)
                        act = {Verb::revoke, 0, act.key, 0, 0, 0, act.base};
                    else
                        return no_change;
                }
            }
            Preparation work;
            const auto result =
                commit(c, key, owner, act,
                       {1, budget.effects - out.effects, budget.events - out.events, 1}, &work, 0,
                       inspect_only);
            if (result.status == invalid_request)
                return no_change;
            if (result.status == effect_limit || result.status == event_limit)
                pending_choice.emplace(std::move(work));
            if (result.status == completed || pending_choice) {
                ++out.processed;
                ++out.decisions;
                out.effects += result.charged.effects;
                out.events += result.charged.events;
            }
            return result.status;
        };
        if (const auto* invitation = i6::get<i6::Proposal>(&e)) {
            const auto work = i6::work(timeline, &e);
            const auto* plan = i6::get<i6::Plan>(work.plan);
            if (!plan || work.node >= plan->nodes.size() || invitation->end <= tick)
                continue;
            const auto& modes = seal->modes;
            const auto mode =
                std::ranges::find(modes, plan->nodes[work.node].definition, &Mode::action);
            if (mode == modes.end())
                continue;
            const auto peer = invitation->participant;
            const Key pair{static_cast<std::uint16_t>(1 + (mode - modes.begin())),
                           std::min(actor, peer), std::max(actor, peer)};
            if (ledger.live.get(pair))
                continue;
            bool processed = false;
            for (auto j = i + 1; j < ids.size(); ++j) {
                const auto* other = i6::get<Bond>(timeline.find(ids[j]));
                if (other && other->key == pair && other->verb == Verb::offer)
                    processed = true;
            }
            if (processed)
                continue;
            const auto status = propose(actor, peer,
                                        {Verb::offer, 0, pair, mode->terms, invitation->end, 0,
                                         lookup(ledger.previous, pair)},
                                        false);
            if (status != no_change)
                return status;
        } else if (const auto* act = i6::get<Bond>(&e)) {
            const auto id = act->verb == Verb::offer ? r.key.id : act->base;
            const auto* q = ledger.offers.get(id);
            if (!q)
                continue;
            const auto pair = q->key;
            const auto peer = q->actor == pair.low ? pair.high : pair.low;
            const auto voted = [&](U who) { return who == pair.low ? q->low : q->high; };
            TimelineStatus status = no_change;
            if (act->verb == Verb::offer && !voted(q->actor))
                status = propose(q->actor, peer, {Verb::yes, 0, pair, 0, 0, 0, id}, false);
            else if (voted(q->actor) && !voted(peer))
                status = propose(peer, q->actor, {Verb::yes, 0, pair, 0, 0, 0, id}, false);
            else if (q->low && q->high)
                status = propose(q->actor, peer,
                                 {Verb::open, 0, pair, 0, 0, 0, id, q->low, q->high}, false);
            if (status != no_change)
                return status;
        } else if (const auto* stimulus = transfer(r)) {
            for (auto person : audience(r)) {
                if (!block().receipts.get({r.key.id, person}))
                    continue;
                const auto peer = stimulus->source == person ? stimulus->target : stimulus->source;
                const auto a = person.value(), b = peer.value();
                for (std::uint16_t mode = 1; mode <= seal->modes.size(); ++mode) {
                    const Key pair{mode, std::min(a, b), std::max(a, b)};
                    if (const auto* live = ledger.live.get(pair)) {
                        const auto status = propose(a, b, {Verb::end, 1, pair, 0, 0, *live}, true);
                        if (status != no_change)
                            return status;
                    }
                    TimelineStatus status = no_change;
                    const auto proposals = ledger.proposals;
                    proposals.each_from({pair, 0}, [&](auto item, bool) {
                        if (item.first != pair)
                            return false;
                        const auto& offer = *ledger.offers.get(item.second);
                        const auto target = offer.actor == a ? item.second
                                            : a == pair.low  ? offer.low
                                                             : offer.high;
                        if (target)
                            status = propose(a, b, {Verb::revoke, 0, pair, 0, 0, 0, target}, true);
                        return status == no_change;
                    });
                    if (status != no_change)
                        return status;
                }
            }
        }
    }
    return no_change;
}
} // namespace corerpg::psych::detail
namespace corerpg::psych::detail {
void Ledger::record(Plane plane, U target, Item item) {
    auto channel = lookup(channels, std::pair{plane, target});
    channel.items.put(++channel.count, item);
    channels.put({plane, target}, channel);
}
std::optional<Page> Root::page(EntityId actor, Plane plane, EntityId scope, U grant,
                               std::size_t limit, const Cursor* cursor) const {
    // All probes use the reader's own directory or a currently authorized
    // scope. No global document ID, personal reason or vital proof escapes.
    if (!seal || !seal->authority->available(seal->lineage) || !actor.is_valid() || !limit ||
        limit > 32 || !capable(actor))
        return {};
    if (plane == Plane::shared) {
        if (scope != actor || grant)
            return {};
    } else if (plane != Plane::registry ||
               !has_organization_authority(block(), organization, actor, scope,
                                           organization::Permission::registry, grant,
                                           timeline.now()))
        return {};
    const auto* channel = ledger.channels.get({plane, scope.value()});
    if (!channel ||
        (cursor && (cursor->session.lock() != session || cursor->actor != actor ||
                    cursor->scope != scope || cursor->plane != plane || cursor->grant != grant ||
                    cursor->count != channel->count || cursor->after >= channel->count)))
        return {};
    Page result;
    U pos = cursor ? cursor->after : 0;
    while (pos < channel->count && result.count < limit)
        result.rows[result.count++] = *channel->items.get(++pos);
    if (pos < channel->count) {
        auto& next = result.next.emplace();
        next.actor = actor;
        next.session = session;
        next.scope = scope;
        next.plane = plane;
        next.grant = grant;
        next.count = channel->count;
        next.after = pos;
    }
    return result;
}
} // namespace corerpg::psych::detail
