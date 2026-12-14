import unittest
import numpy as np
import torch
from sense_neural_student import input_rows,batch_inputs,ContextStudent,teacher_targets,classify

class NeuralStudentTests(unittest.TestCase):
    def test_exact_target_regions_and_padding(self):
        rows=[{"word":"銀行","text":"𠀀<銀行>後"},{"word":"行","text":"<行>"}]
        samples=input_rows(rows,{"銀":2,"行":3,"後":4})
        self.assertEqual(samples[0],([1,2,3,4],[0,1,1,2]))
        self.assertEqual(samples[1],([3],[1]))
        torch.manual_seed(0)
        net=ContextStudent(5,dim=4).eval()
        with torch.inference_mode():
            a=net(*batch_inputs(samples,[1]))[0]
            b=net(*batch_inputs(samples,[0,1]))[1]
        torch.testing.assert_close(a,b,rtol=1e-5,atol=1e-6)
    def test_teacher_centers_only_supplied_rows(self):
        rows=[{"word":"甲"},{"word":"甲"},{"word":"乙"},{"word":"乙"}]
        vectors={0:np.array([9.,2.,0.]),1:np.array([11.,4.,0.]),2:np.array([99.,9.,3.]),3:np.array([101.,11.,3.])}
        result=teacher_targets(rows,vectors,1)
        self.assertEqual(set(result),set(vectors))
        np.testing.assert_allclose(result[0],-result[1],atol=1e-6)
        np.testing.assert_allclose(result[2],-result[3],atol=1e-6)
    def test_unseen_sense_stays_in_denominator(self):
        train=[{"word":"行","text":"甲<行>乙","gold":"a"},{"word":"行","text":"丙<行>丁","gold":"b"}]
        dev=[{"word":"行","text":"甲<行>乙","gold":"a"},{"word":"行","text":"甲<行>丙","gold":"c"}]
        v={0:np.array([1.,0.]),1:np.array([-1.,0.])}
        out=classify(train,dev,v,v,2)
        for r in out.values():
            self.assertEqual(r["covered"],2)
            self.assertLessEqual(r["accuracy"],.5)
            self.assertEqual(r["rareN"],2)
if __name__=="__main__":unittest.main()
