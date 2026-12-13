import unittest
from sense_encoder import prepare,target_indices

class EncoderTests(unittest.TestCase):
    def test_target(self):
        self.assertEqual(prepare("研究","他正在<研究>歷史。"),("他正在研究歷史。",3,5))
        self.assertIsNone(prepare("研究","<研究>又<研究>"))
        text,start,end=prepare("研究","甲"*100+"<研究>"+"乙"*100)
        self.assertEqual((len(text),start,end),(50,24,26))
        self.assertEqual(target_indices([(0,0),(0,1),(1,2),(2,3),(3,4),(0,0)],1,3),[2,3])
        self.assertEqual(target_indices([(0,2),(2,3)],1,3),[])
        self.assertEqual(target_indices([(1,2)],1,3),[])

if __name__=="__main__":unittest.main()
