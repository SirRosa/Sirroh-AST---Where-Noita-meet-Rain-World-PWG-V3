"""CP100 R05 synthetic observation controls, not native runtime."""
import unittest
from test_send_trace import report,output,tick,view

def conn(sample=1,ready=0,queued=64000,buffer=64,speed=10000,authority=1,count=1,present=1,state=3):
    return (f"LogGP020C: Display: J3H_NP_CONN sample={sample} authority={authority} count={count} present={present}"
            f" state={state} ready={ready} queued_bits={queued} send_buffer_bits={buffer} net_speed={speed}")
def proxy(kind="ap",sample=1,player=257,role=3,remote=2,typed=1,present=1,cached=514,callback=1,sim=1):
    return (f"LogGP020C: Display: J3H_NP_PROXY sample={sample} player={player} role={role} remote={remote}"
            f" kind={kind} typed={typed} present={present} cached={cached} callback={callback} sim_proxy={sim}")
def group(sample=1,ready=0,queued=64000,ap=None,sp=None,with_conn=True):
    return ([tick(sample,authority=1,pending=514+sample,offset=0)] +
            ([conn(sample,ready,queued)] if with_conn else [])+
            [view(sample=sample),view(own=1,player=256,sample=sample).replace("remote=2","remote=1"),
             ap or proxy(sample=sample),sp or proxy("sp",sample,player=256,remote=1)])
def run(rows=(),out=True,c=()):
    return report(([output()] if out else [])+list(rows),c)["connection_trace"]
class ConnReview(unittest.TestCase):
    def test_all_not_ready_positive_debt(self):
        r=run(group()+group(2))
        self.assertEqual(r["region"],"ALL_COVERED_CONNECTION_SAMPLES_NOT_READY_POSITIVE_DEBT")
        self.assertEqual(r["both_expected_proxies_bound_and_pending"]["count"],2)
        self.assertEqual(r["debt_bits"]["min"],64064)
        self.assertAlmostEqual(r["paired_connection"]["first"]["connection"]["debt_div_rate_seconds"],.8008)
    def test_const_ready_over_debt(self):
        r=run(group(ready=1,queued=64000))
        self.assertFalse(r["all_covered_not_ready_positive_debt"])
        self.assertEqual(r["region"],"READY_SAMPLE_WITH_BOUND_PROXY_CACHE_REACHING_SEED")
    def test_negative_debt(self):
        r=run(group(ready=1,queued=-100))
        self.assertEqual(r["debt_bits"]["min"],-36)
        self.assertEqual(r["ready"]["first"]["connection"]["debt_div_rate_seconds"],0)
    def test_unknown_rate(self):
        rows=group();rows[1]=conn(speed=0)
        self.assertIsNone(run(rows)["paired_connection"]["first"]["connection"]["debt_div_rate_seconds"])
    def test_one_missing_sample_prevents_all(self):
        r=run(group()+group(2,with_conn=False))
        self.assertFalse(r["all_covered_not_ready_positive_debt"])
        self.assertEqual(r["paired_connection"]["count"],1)
    def test_multiple_connections_not_assumed(self):
        rows=group();rows[1]=conn(count=2,present=0,state=-1,ready=-1,queued=-1,buffer=-1,speed=-1)
        self.assertEqual(run(rows)["region"],"NO_UNAMBIGUOUS_POST_ACK_CONNECTION_OBSERVED")
    def test_duplicate_conn_excluded(self):
        r=run(group()+[conn()])
        self.assertEqual(r["paired_connection"]["count"],0)
    def test_duplicate_world_excluded(self):
        self.assertEqual(run(group()+group())["covered_post_ack"]["count"],0)
    def test_no_mapped_output(self):
        self.assertEqual(run(group(),out=False)["region"],"NO_MAPPED_POST_ACK_SAMPLES")
    def test_wrong_role_proxy_not_bound(self):
        r=run(group(ap=proxy(role=2),ready=1))
        self.assertEqual(r["both_expected_proxies_bound_and_pending"]["count"],0)
        self.assertEqual(r["ready_observed_unbound"]["count"],0)
    def test_unbound_observed(self):
        self.assertEqual(run(group(ready=1,ap=proxy(callback=0)))["region"],"READY_SAMPLE_WITH_OBSERVED_PROXY_ABSENT_OR_UNBOUND")
    def test_absent_typed(self):
        r=run(group(ready=1,ap=proxy(typed=0,present=0,cached=-1,callback=-1,sim=-1)))
        self.assertEqual(r["ready_observed_unbound"]["count"],1)
    def test_stale_cache(self):
        self.assertEqual(run(group(ready=1,ap=proxy(cached=513)))["region"],"READY_SAMPLE_WITH_PROXY_CACHE_BELOW_FIRST_SEED")
    def test_does_not_invent_invalid_conn(self):
        with self.assertRaises(ValueError):run(group()[:1]+[conn(present=0)])
    def test_echo_ignored(self):
        rows=group();rows[1]=rows[1].replace("LogGP020C: Display:","python echo")
        self.assertEqual(run(rows)["paired_connection"]["count"],0)
    def test_client_not_host_readiness(self):
        self.assertEqual(run([],c=[tick(),conn(authority=0)])["paired_connection"]["count"],0)
    def test_invalid_signed_queue(self):
        rows=group();rows[1]=conn(queued=2**31)
        with self.assertRaises(ValueError):run(rows)
if __name__=="__main__":unittest.main(verbosity=2)
