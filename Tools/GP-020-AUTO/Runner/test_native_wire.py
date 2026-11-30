import unittest
from native_wire import *
class NativeCodec(unittest.TestCase):
    def test_wire_and_actual_ack(self):
        ident={"run_id":"run","role":"host","attempt":1,"pid":42,"nonce":"a"*32,"pawn_id":"p:1","pawn_epoch":1,"ready_epoch":2}
        req=request(ident,1,1,"hold","D",1000,500,now=10000)
        self.assertEqual(req["issued_utc_ms"],10000)
        self.assertEqual(req["phase"],"gameplay")
        ack={"version":1,"transport_seq":1,"command_seq":1,**ident,"accepted":True,"reason":"ok","state_seq":20,"frame":10,"utc_ms":10100,"injection_layer":"game_viewport_fkey"}
        self.assertEqual(validate_ack(ack,req,ident,19,now=10120),ack)
        forged={**req,"role":"client"}
        denied={**ack,"accepted":False,"reason":"identity"}
        self.assertEqual(validate_ack(denied,forged,ident,19,now=10120),denied)
        for k,v in (("role","client"),("ready_epoch",1),("state_seq",18),("utc_ms",0)):
            with self.assertRaises(RuntimeError):validate_ack({**ack,k:v},req,ident,19,now=10120)
        for op,key,ttl,lease in (("hold","F8",1000,500),("hold","D",5001,500),("hold","D",1000,2001),("cancel","D",1000,0)):
            with self.assertRaises(RuntimeError):request(ident,1,1,op,key,ttl,lease)
    def test_native_launch_default_denied(self):
        from protocol import NativeAdapter
        with self.assertRaises(RuntimeError):NativeAdapter().launch()
if __name__=="__main__":unittest.main()
