import unittest
import numpy as np
from sense_static import DIM,WINDOWS,dense_features,build_table,vocabulary,mixed_labels

class Tokenizer:
    unk_token="[UNK]"
    def __init__(self,chars):self.vocab={c:i for i,c in enumerate(chars)}
    def get_vocab(self):return self.vocab
    def convert_tokens_to_ids(self,c):return self.vocab[c]

class StaticTests(unittest.TestCase):
    def test_direction_and_missing(self):
        table={"甲":np.ones(DIM,dtype=np.float32),"乙":np.full(DIM,2,dtype=np.float32)}
        x=dense_features("打","甲<打>乙",table,np)
        self.assertEqual(x.shape,(2*len(WINDOWS)*(DIM+1),))
        self.assertEqual(x[0],1)
        self.assertEqual(x[len(WINDOWS)*(DIM+1)],2)
        self.assertTrue(np.isfinite(dense_features("打","<打>丙",table,np)).all())
        self.assertEqual(dense_features("打","<打>又<打>",table,np).sum(),0)
    def test_mixed_supervision(self):
        rows=[{"word":"甲","text":"他<甲>乙","gold":"a"},{"word":"甲","text":"他<甲>丙","gold":"b"}]
        targets={("甲","他<甲>乙"):{"a":.6,"b":.4}}
        src,labels,weights=mixed_labels(rows,targets,.5)
        self.assertEqual(src,[0,0,1])
        self.assertEqual(labels,["a","b","b"])
        np.testing.assert_allclose(weights,[.8,.2,1.])
        self.assertEqual(mixed_labels(rows,targets,0),([0,1],["a","b"],[1.,1.]))
        with self.assertRaises(ValueError):mixed_labels(rows,{("甲","他<甲>乙"):{"unknown":1.}},.5)
    def test_table(self):
        chars=[chr(0x4e00+i) for i in range(64)]
        tok=Tokenizer(chars)
        matrix=np.random.default_rng(0).normal(size=(64,64)).astype(np.float32)
        table,q,scale=build_table(chars,tok,matrix,np)
        self.assertEqual(q.dtype,np.int8)
        self.assertEqual(q.shape,(64,DIM))
        self.assertTrue(np.allclose(table[chars[0]],q[0]*scale))
        self.assertEqual(vocabulary([{"word":"打","text":chars[0]+"<打>"+chars[1]}],tok),chars[:2])

if __name__=="__main__":unittest.main()
