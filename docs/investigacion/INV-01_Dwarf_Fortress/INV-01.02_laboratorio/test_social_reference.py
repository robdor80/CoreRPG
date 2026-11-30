import unittest
from social_reference import World, SHORT, LONG

class TestOracle(unittest.TestCase):
    def rescue(self,w): return w.experience('E1',1,'B','A',['A','B'],'rescue')
    def test_experience_changes_decision(self):
        w=World(); before=w.choose('A',['B','C']); self.rescue(w)
        self.assertEqual(before['action'],'rest')
        self.assertEqual(w.choose('A',['B','C'])['action'],'social:B')
        self.assertEqual(w.choose('A',['B','C'])['cause'],'E1')
    def test_direction(self):
        w=World(); self.rescue(w)
        self.assertGreater(w.minds['A'].trust['B'],0)
        self.assertNotIn('A',w.minds['B'].trust)
    def test_no_omniscience(self):
        w=World(); self.rescue(w)
        self.assertFalse(w.minds['C'].recent); self.assertFalse(w.minds['C'].trust)
    def test_different_reactions(self):
        w=World(); self.rescue(w)
        self.assertNotEqual(w.minds['A'].recent[0]['valence'],w.minds['B'].recent[0]['valence'])
    def test_fundamental_change(self):
        w=World(); self.rescue(w)
        r=w.minds['A'].fundamental[0]; self.assertEqual((r['old'],r['new']),(80,75))
    def test_exact_restore_and_continuation(self):
        w=World(); self.rescue(w); r=World.restore(w.save()); self.assertEqual(w.save(),r.save())
        for x in (w,r): x.experience('E2',3,'C','A',['A','C'],'help')
        self.assertEqual(w.save(),r.save())
    def test_rejected_no_mutation(self):
        w=World(); self.rescue(w); b=w.save()
        with self.assertRaises(ValueError): w.experience('E2',0,'B','A',['A'],'help')
        self.assertEqual(b,w.save())
    def test_duplicate_no_mutation(self):
        w=World(); self.rescue(w); b=w.save(); self.assertFalse(self.rescue(w)); self.assertEqual(b,w.save())
    def test_conflicting_id(self):
        w=World(); self.rescue(w); b=w.save()
        with self.assertRaises(ValueError): w.experience('E1',1,'B','A',['A','B'],'conflict')
        self.assertEqual(b,w.save())
    def test_bounded_retention(self):
        w=World(); self.rescue(w)
        for i in range(2,40): w.experience(f'E{i}',i,'B','A',['A'],'conflict')
        m=w.minds['A']; self.assertLessEqual(len(m.recent),SHORT); self.assertLessEqual(len(m.consolidated),LONG)
        self.assertEqual(len(m.fundamental),1); self.assertIn(m.fundamental[0]['id'],w.events)
        self.assertIn(m.last_cause['B'],w.events)
    def test_order_canonical(self):
        a=World(); b=World(); self.rescue(a); b.experience('E1',1,'B','A',['B','A','A'],'rescue')
        self.assertEqual(a.save(),b.save()); self.assertEqual(a.choose('A',['B','C']),b.choose('A',['C','B']))
    def test_decision_pure_and_eligibility(self):
        w=World(); self.rescue(w); b=w.save(); self.assertEqual(w.choose('A',['C'])['action'],'rest'); self.assertEqual(b,w.save())

if __name__=='__main__': unittest.main()
