"""Pure candidate codec for AUTO-B WireContract @619bf24. No UE launch/send."""
from protocol import *
KEYS={"A","D","SpaceBar","LeftControl","LeftShift"}
OPS={"press","hold","release","cancel","capture"}
NATIVE_ID=("run_id","role","attempt","pid","nonce","pawn_id","pawn_epoch","ready_epoch")

def request(identity,transport_seq,command_seq,op,key,ttl_ms,lease_ms,now=None):
    """Build only; caller MUST first establish actual full_pair and native proof."""
    require(set(identity)==set(NATIVE_ID),"native identity schema")
    require(identity["role"] in ("host","client","standalone"),"native role")
    require(all(type(identity[k]) is int and identity[k]>0 for k in ("attempt","pid")),"native PID/attempt")
    require(all(type(identity[k]) is int and identity[k]>=0 for k in ("pawn_epoch","ready_epoch")),"native epoch")
    require(all(isinstance(identity[k],str) and identity[k] for k in ("run_id","nonce","pawn_id")),"native identity")
    require(all(type(n) is int and 1<=n<=512 for n in (transport_seq,command_seq)),"native sequence")
    require(op in OPS and (key in KEYS if op in ("press","hold","release") else key==""),"native key/op")
    require(type(ttl_ms) is int and 1<=ttl_ms<=5000,"native TTL")
    require(type(lease_ms) is int and (1<=lease_ms<=2000 if op in ("press","hold") else lease_ms==0),"native lease")
    return {"version":1,"transport_seq":transport_seq,"command_seq":command_seq,
            **identity,"phase":"gameplay","op":op,"key":key,"issued_utc_ms":unix_ms() if now is None else now,
            "ttl_ms":ttl_ms,"lease_ms":lease_ms}

def validate_ack(ack,req,actual_identity,min_state_seq,now=None):
    """Rejected request may echo actual live identity, not forged request fields."""
    require(ack.get("version")==1 and ack.get("transport_seq")==req["transport_seq"]
            and ack.get("command_seq")==req["command_seq"],"native ACK sequence")
    for k in NATIVE_ID:
        require(type(ack.get(k)) is type(actual_identity[k]) and ack[k]==actual_identity[k],"native ACK actual identity: "+k)
    require(type(ack.get("accepted")) is bool and isinstance(ack.get("reason"),str) and bool(ack["reason"]),"native ACK verdict")
    require(ack.get("injection_layer")=="game_viewport_fkey","native injection layer")
    require(type(ack.get("state_seq")) is int and ack["state_seq"]>=min_state_seq and type(ack.get("frame")) is int and ack["frame"]>=0,"native ACK progress")
    require(type(ack.get("utc_ms")) is int and -250<=(unix_ms() if now is None else now)-ack["utc_ms"]<=5000,"native ACK stale")
    return ack

def capture_integrity(root,ack,req):
    """Byte integrity only; caller still needs decode, nonblack and camera/epoch checks."""
    require(req["op"]=="capture" and ack["accepted"] is True and ack.get("capture_kind")=="game_viewport","not viewport evidence")
    expected="frame-%06d.png"%req["transport_seq"]
    require(ack.get("file")==expected,"capture filename")
    require(type(ack.get("width")) is int and 320<=ack["width"]<=1920 and type(ack.get("height")) is int and 180<=ack["height"]<=1080,"capture dimensions")
    require(type(ack.get("bytes")) is int and 0<ack["bytes"]<=16*1024*1024,"capture size")
    require(all(type(ack.get(k)) is int and ack[k]>=0 for k in ("draw_frame","requested_state_seq")),"capture frame/state")
    require(isinstance(ack.get("camera"),str) and bool(ack["camera"]) and isinstance(ack.get("rhi"),str) and bool(ack["rhi"]),"capture camera/RHI")
    path=child(root/"auto-control"/expected,root)
    require(path.stat().st_size==ack["bytes"] and digest(path)==ack["sha256"],"capture bytes/hash mismatch")
    with path.open("rb") as f:require(f.read(8)==b"\x89PNG\r\n\x1a\n","not PNG signature")
    return {"path":expected,"sha256":ack["sha256"],"scope":"bytes_only","visual":"NOT_RUN"}
