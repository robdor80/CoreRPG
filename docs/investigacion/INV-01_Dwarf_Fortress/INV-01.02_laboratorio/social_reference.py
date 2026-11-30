"""INV-01.02: executable design oracle, NOT production CoreRPG.
Only standard library. Synthetic domain, integer tick, single writer, explicit
observer grants and eligible options. No engine, network, provider or game save.
"""
from dataclasses import dataclass, asdict, field
import json
from copy import deepcopy

SHORT, LONG = 4, 3  # deliberately tiny to exercise overflow; not game budgets

def clamp(x, lo, hi):
    return min(hi, max(lo, x))

@dataclass
class Mind:
    sensitivity: int = 50
    trust: dict = field(default_factory=dict)
    last_cause: dict = field(default_factory=dict)
    recent: list = field(default_factory=list)
    consolidated: list = field(default_factory=list)
    fundamental: list = field(default_factory=list)
    stress: int = 0
    social_need: int = 60

class World:
    def __init__(self):
        self.tick = 0
        self.minds = {k: Mind(sensitivity=v) for k, v in [('A', 80), ('B', 25), ('C', 50)]}
        self.events = {}  # unbounded synthetic privileged ledger, not production design

    def save(self):
        return json.dumps({'tick': self.tick, 'events': self.events,
            'minds': {k: asdict(v) for k,v in self.minds.items()}},
            sort_keys=True, separators=(',', ':')).encode()

    @classmethod
    def restore(cls, data):
        # Only a trusted, self-generated laboratory snapshot; NOT an untrusted save parser.
        state = json.loads(data)
        w = cls(); w.tick = state['tick']; w.events = state['events']
        w.minds = {k: Mind(**v) for k,v in state['minds'].items()}
        return w

    def experience(self, eid, tick, helper, beneficiary, observers, kind):
        """Trusted caller supplies validated witnesses; no inference from location.
        Only beneficiary receives directed trust change. A witness can remember the
        event without inheriting the beneficiary's trust. No automatic reverse link.
        """
        obs = sorted(set(observers))
        event = {'tick':tick, 'helper':helper, 'beneficiary':beneficiary,
                 'observers':obs, 'kind':kind}
        if eid in self.events:
            if self.events[eid] != event: raise ValueError('conflicting event id')
            return False
        if (not isinstance(tick, int) or tick < self.tick or helper == beneficiary
            or kind not in ('help', 'conflict', 'rescue')
            or any(k not in self.minds for k in [helper, beneficiary, *obs])):
            raise ValueError('invalid event')
        staged = deepcopy(self.minds)
        base = {'help':20, 'conflict':-25, 'rescue':65}[kind]
        for k in obs:
            m = staged[k]
            magnitude = abs(base) * (50 + m.sensitivity) // 100
            valence = magnitude if base > 0 else -magnitude
            episode = {'id':eid, 'tick':tick, 'kind':kind, 'helper':helper,
                       'beneficiary':beneficiary, 'valence':valence, 'salience':abs(valence)}
            m.recent.append(episode)
            # Deterministic eviction, no stochastic or wall-clock inputs.
            m.recent.sort(key=lambda e: (-e['salience'], -e['tick'], e['id']))
            overflow = m.recent[SHORT:]; m.recent = m.recent[:SHORT]
            # A high-salience overflow is offered to a separately bounded memory.
            m.consolidated.extend(e for e in overflow if e['salience'] >= 25)
            m.consolidated.sort(key=lambda e: (-e['salience'], -e['tick'], e['id']))
            m.consolidated = m.consolidated[:LONG]
            m.stress = clamp(m.stress - valence // 4, 0, 100)
            if k == beneficiary:
                m.trust[helper] = clamp(m.trust.get(helper, 0) + valence, -100, 100)
                m.last_cause[helper] = eid
                # A SINGLE synthetic rule with an explicit lifetime cap.
                if kind == 'rescue' and magnitude >= 70 and not m.fundamental:
                    old = m.sensitivity; m.sensitivity = clamp(old - 5, 0, 100)
                    m.fundamental.append({'id':eid, 'trait':'sensitivity', 'old':old,
                                          'new':m.sensitivity, 'tick':tick})
        self.minds = staged; self.events[eid] = event; self.tick = tick
        return True

    def choose(self, actor, eligible):
        """Pure selection from caller-authorized, viable candidates; no commit.
        Candidate IDs are passed by trust boundary, not discovered in WorldState.
        Tie breaks by stable candidate ID. Decision reads only own state.
        """
        m = self.minds[actor]
        choices = [(0, 'rest')]
        for target in sorted(set(eligible)):
            if target != actor:
                choices.append((m.social_need - 60 + m.trust.get(target,0), 'social:'+target))
        score, action = sorted(choices, key=lambda x:(-x[0],x[1]))[0]
        return {'action':action, 'score':score,
                'cause':m.last_cause.get(action.split(':',1)[1]) if action.startswith('social:') else None}

if __name__ == '__main__':
    w=World(); print('Antes:', w.choose('A',['B','C']))
    w.experience('E1',1,'B','A',['A','B'],'rescue')
    print('Después:', w.choose('A',['B','C']))
    print('Confianza A→B:', w.minds['A'].trust.get('B',0), 'B→A:', w.minds['B'].trust.get('A',0))
    print('Recuerdos de C (ausente):', len(w.minds['C'].recent))
    print('Cambio fundamental:', w.minds['A'].fundamental)
    print('Continuidad exacta:', World.restore(w.save()).save() == w.save())
