import unittest
import numpy as np
from types import SimpleNamespace
from sklearn.feature_extraction import DictVectorizer
from static_compress import FeatureIndex,compile_static,finalize_static
from sense_compress import new_stats

class StaticCompressionTests(unittest.TestCase):
    def test_dense_coefficients_survive_lexical_pruning(self):
        v=DictVectorizer().fit([{f"lex:{i}":1. for i in range(300)}])
        index=FeatureIndex(v,3)
        w=np.array([[1.]*300+[.01,.02,.03]])
        clf=SimpleNamespace(coef_=w,intercept_=np.array([0.]),classes_=np.array(["a","b"]))
        result=compile_static("甲",index,clf,256,np)
        self.assertEqual(len(result["features"]),259)
        self.assertEqual(result["features"][-3:],["@static:0","@static:1","@static:2"])
        self.assertEqual(len(result["rows"][0]["weights"]),259)
        self.assertRaises(ValueError,compile_static,"甲",index,clf,10,np)
    def test_grammar_weights_have_independent_budget(self):
        v=DictVectorizer().fit([{f"lex:{i}":1. for i in range(300)}])
        index=FeatureIndex(v,3,87)
        clf=SimpleNamespace(coef_=np.array([[1.]*300+[.01]*90]),intercept_=np.array([0.]),classes_=np.array(["a","b"]))
        result=compile_static("甲",index,clf,256,np)
        self.assertEqual(len(result["features"]),346)
        self.assertEqual(sum(f.startswith("@grammar:") for f in result["features"]),87)
        self.assertEqual(sum(f.startswith("@static:") for f in result["features"]),3)
        self.assertEqual(len(result["rows"][0]["weights"]),346)
    def test_table_storage_included(self):
        q=np.zeros((2,32),dtype=np.int8)
        report=finalize_static(new_stats(),1,["甲","乙"],q,.05)
        self.assertEqual(report[0]["tableBytes"],64)
        self.assertGreater(report[0]["jsonBytes"],64)
        self.assertGreater(report[0]["gzipBytes"],0)

if __name__=="__main__":unittest.main()
