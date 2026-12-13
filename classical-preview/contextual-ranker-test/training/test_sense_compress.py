import unittest
import numpy as np
from sklearn.feature_extraction import DictVectorizer
from sklearn.linear_model import LogisticRegression
from sense_compress import compile_word,probabilities,new_stats,add_word,finalize

class CompressionTests(unittest.TestCase):
    def test_binary_and_multiclass(self):
        for labels in (["a","a","b","b","a","b"],["a","a","b","b","c","c"]):
            v=DictVectorizer(sparse=True)
            x=v.fit_transform([{f"x{j}":1. for j in (i,i%3)} for i in range(6)])
            clf=LogisticRegression(C=4,random_state=0).fit(x,labels)
            entry=compile_word("甲",v,clf,256,np)
            reference=clf.predict_proba(x)
            p=probabilities(entry,x,v,np)
            self.assertTrue(np.allclose(p,reference,atol=.0001))
            self.assertTrue(np.allclose(p.sum(1),1))
            stats=new_stats()
            add_word(stats,"甲",v,clf,x,[{"gold":s} for s in labels],reference,np)
            results=finalize(stats,len(labels))
            self.assertTrue(all(s["referenceAgreementRate"]==1 and s["gzipBytes"]>0 for s in results))

if __name__=="__main__":unittest.main()
