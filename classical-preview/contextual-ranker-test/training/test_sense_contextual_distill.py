import unittest
import numpy as np
from sense_contextual_distill import discriminative_targets
from sense_distill import fold

class ContextualDistillTests(unittest.TestCase):
    def test_group_disjoint_targets(self):
        rows=[]
        for i in range(60):
            rows.append({"word":"行","text":chr(0x4e00+i)+"<行>甲","gold":"a" if i%2 else "b"})
        vectors={i:np.array([1. if i%2 else -1.,0.]) for i in range(len(rows))}
        targets,correct=discriminative_targets(rows,vectors,np,2)
        self.assertEqual(len(targets),len(rows))
        self.assertEqual(correct,len(rows))
        for i,p in targets.items():
            self.assertAlmostEqual(sum(p.values()),1)
            self.assertLessEqual(set(p),{r["gold"] for r in rows if fold(r)!=fold(rows[i])})
    def test_missing_representation(self):
        rows=[{"word":"行","text":"甲<行>乙","gold":"a"},{"word":"行","text":"丙<行>丁","gold":"b"}]
        self.assertEqual(discriminative_targets(rows,{},np,2),({},0))
if __name__=="__main__":unittest.main()
