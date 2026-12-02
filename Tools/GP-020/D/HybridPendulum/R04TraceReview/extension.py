# R04 extension inserted into the existing CP89 reader, not a second reader.
SEND_TRACE_TAGS = frozenset(("J3H_NP_TRACE","J3H_NP_OUTPUT","J3H_NP_TICK","J3H_NP_VIEW","J3H_NP_REP_PROPERTY"))

def send_trace_inventory(H, C, epoch, client_player, client_key, origin, final_frame, archive):
    """Sampled evidence only. Never infer actual send callback or no invocation
    from bounded trace silence, pending view, aggregate bytes or property names."""
    phases=("enter","protocol","header","exit")
    def flag(d,key):
        x=integer(d,key)
        require(x in (0,1),"invalid trace flag "+key)
        return x
    def role(e,side):
        calls={}
        for line,d in e.get("J3H_NP_TRACE",[]):
            load,save=flag(d,"loading"),flag(d,"saving")
            direction="load" if load and not save else "save" if save and not load else "other"
            seq=integer(d,"seq",1)
            require(seq<=64 or (seq<=8192 and seq%128==0),"unexpected trace sample serial")
            phase=d.get("phase","")
            require(phase in phases,"invalid archive trace phase")
            known=flag(d,"success_known")
            success=flag(d,"success")
            require(known==int(phase=="exit") and (known or not success),"invalid trace success phase")
            row={"line":line,"protocol":integer(d,"protocol"),"authority":flag(d,"authority"),
                 "epoch":integer(d,"epoch",-1),"frame":integer(d,"frame",-1),
                 "geometry":integer(d,"geometry",-1),"own":integer(d,"own",-1),
                 "raw":integer(d,"bytes",-1),"error":flag(d,"error"),
                 "success":success if known else None,
                 "position":integer(d,"pos",-1),"monotonic":number(d,"monotonic")}
            call=calls.setdefault((direction,seq),{})
            require(phase not in call,"duplicate archive trace phase")
            call[phase]=row
        inventory=[]
        for (direction,seq),p in calls.items():
            ordered=[p[x]["line"] for x in phases if x in p]
            require(ordered==sorted(ordered),"archive trace phase ordering")
            # A load's enter fields are defaults, not wire evidence. A save
            # entry may identify the actual object even if the header failed.
            observed=p.get("header") or p.get("protocol")
            if observed is None and direction=="save":
                observed=p.get("enter")
            elif observed is None:
                observed=None
            exitrow=p.get("exit")
            header=p.get("header")
            is5=bool(observed and observed["protocol"]==5)
            stamp=header
            if direction=="save" and stamp is None:
                stamp=p.get("enter")
            selected=bool(is5 and stamp and stamp["epoch"]==epoch and stamp["own"]==client_key)
            inventory.append({"direction":direction,"sequence":seq,"phases":p,
                "sampled_np5":is5,"selected_owner_stamp":selected,
                "early_error":bool(is5 and (not header or header["error"]) and exitrow and
                                   (exitrow["error"] or not exitrow["success"])),
                "successful_exit":bool(is5 and exitrow and exitrow["success"] and not exitrow["error"]),
                "incomplete":not ("enter" in p and "exit" in p)})
        inventory.sort(key=lambda c:min(x["line"] for x in c["phases"].values()))
        outputs=[]
        for line,d in e.get("J3H_NP_OUTPUT",[]):
            if (integer(d,"player",-1)!=client_player or integer(d,"role")!=3 or
                flag(d,"seed")!=1 or integer(d,"protocol",-1)!=5 or
                integer(d,"epoch",-1)!=epoch or integer(d,"own",-1)!=client_key or
                flag(d,"authority")!=1):continue
            f=integer(d,"frame",1);native=integer(d,"native")
            if origin is None or final_frame is None or f<final_frame or native!=origin+f-1:continue
            count=integer(d,"count",1);types=d.get("types","").split(",")
            require(len(types)==count and any(t.endswith("PWGv3D32SyncState") for t in types),
                    "selected output collection/type mismatch")
            outputs.append({"line":line,"frame":f,"native":native,"raw":integer(d,"raw",1),
                            "count":count,"types":types})
        views=[]
        expected_role=3 if side=="host" else 2
        for line,d in e.get("J3H_NP_VIEW",[]):
            if integer(d,"player",-1)!=client_player or integer(d,"role")!=expected_role:continue
            kind=d.get("kind")
            require(kind in ("cached","pending","presentation"),"unexpected view kind")
            sample=integer(d,"sample",1);require(sample<=160,"trace view sample bound")
            seed=flag(d,"seed");protocol=integer(d,"protocol",-1)
            owner=integer(d,"own",-1);observed_epoch=integer(d,"epoch",-1)
            frame=integer(d,"frame",-1);raw=integer(d,"raw",-1)
            count=integer(d,"count");types=d.get("types","").split(",") if count else []
            require(len(types)==count,"selected view collection/type count mismatch")
            if seed:
                require(any(t.endswith("PWGv3D32SyncState") for t in types),"view seed/type mismatch")
            selected=bool(seed and protocol==5 and observed_epoch==epoch and owner==client_key and frame>0 and raw>0)
            # Preserve actual role-bound seedless, wrong-epoch and other
            # protocol views, not just successful typed views.
            views.append({"line":line,"sample":sample,"kind":kind,
                          "frame":frame,"view":integer(d,"view",-1),"raw":raw,
                          "seed":seed,"protocol":protocol,"epoch":observed_epoch,
                          "own":owner,"count":count,"types":types,
                          "selected_current_profile":selected})
        ticks=[]
        for line,d in e.get("J3H_NP_TICK",[]):
            if not flag(d,"active"):continue
            sample=integer(d,"sample",1);require(sample<=160,"trace tick sample bound")
            ticks.append({"line":line,"sample":sample,"authority":flag(d,"authority"),
                          "pending":integer(d,"pending",-1),"offset":integer(d,"offset",-(2**31)),
                          "latest_ap":integer(d,"latest_ap",-1),"latest_sp":integer(d,"latest_sp",-1),
                          "in_total":integer(d,"in_total",-1),"out_total":integer(d,"out_total",-1)})
        return {"role":side,"sampled_calls":inventory,"selected_outputs":outputs,
                "selected_views":views,"active_ticks":ticks,
                "reflected_property_count":len(e.get("J3H_NP_REP_PROPERTY",[]))}
    h,c=role(H,"host"),role(C,"client")
    save=[x for x in h["sampled_calls"] if x["direction"]=="save" and x["sampled_np5"]]
    load=[x for x in c["sampled_calls"] if x["direction"]=="load" and x["sampled_np5"]]
    owned_save=[x for x in save if x["selected_owner_stamp"]]
    owned_load=[x for x in load if x["selected_owner_stamp"]]
    first=min((x["native"] for x in h["selected_outputs"]),default=None)
    ticks=[x for x in c["active_ticks"] if not x["authority"] and x["pending"]>=0 and first is not None
           and x["pending"]+x["offset"]>=first]
    stalled=bool(ticks and all(x["latest_ap"]<first and x["latest_sp"]<first for x in ticks))
    # Preserve CP89's stronger successful-save/load/receipt evidence. These
    # regions narrow observed evidence only; never claim root cause.
    if archive["region"]!="NO_HOST_SAVE_FOR_CLIENT":
        region=archive["region"]
    elif any(x["early_error"] for x in owned_save):
        region="SAMPLED_HOST_NP5_EARLY_ERROR"
    elif any(x["successful_exit"] for x in owned_save):
        region="SAMPLED_HOST_NP5_EXIT_SUCCESS_NO_COMPACT_SUCCESS_MARKER"
    elif owned_save:
        region="SAMPLED_HOST_NP5_ENTRY_NO_SUCCESS_OBSERVED"
    elif save:
        region="SAMPLED_HOST_NP5_OTHER_OR_UNATTRIBUTED_OWNER"
    elif h["selected_outputs"]:
        region="VALID_OUTPUT_OBSERVED_NO_SAMPLED_NP5_SAVE_ENTRY"
    else:
        region="NO_EXACT_SELECTED_NP5_OUTPUT_OBSERVED"
    return {"region":region,"host":h,"client":c,
            "sampled_host_np5_save_count":len(save),"sampled_client_np5_load_count":len(load),
            "sampled_selected_save_count":len(owned_save),"sampled_selected_load_count":len(owned_load),
            "first_selected_output_native":first,"client_post_output_clock_samples":len(ticks),
            "both_headers_below_first_output_within_samples":stalled,
            "limitations":["Bounded samples are not all serializer invocations or actual packets.",
                "Load enter is not a wire stamp; owner attribution needs header.",
                "Output/pending/cached/presentation and reflected properties are not selected native replication frame or callback.",
                "Header stall is relative to observed global frame mapping, not network latency.",
                "Archive position is not packet bits; net totals are not per-state bytes.",
                "No native gameplay or root-cause verdict from this inventory."]}

