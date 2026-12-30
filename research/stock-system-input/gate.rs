//! Experimental, OS-independent admission policy for stock-layout input.
//! No keystroke listener, typed text, OS calls, telemetry or persistence.
//! A future OS adapter must provide positive, fresh field evidence; this
//! policy does not infer a field's safety from its application name.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
enum Fact { Yes, No, Unknown }

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
struct Focus {
    desktop: u64,
    process: u32,
    thread: u32,
    root: u64,
    element: u64,
    layout: u64,
}
impl Focus {
    fn identified(self) -> bool {
        self.desktop != 0 && self.process != 0 && self.thread != 0 &&
        self.root != 0 && self.element != 0 && self.layout != 0
    }
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
struct Evidence {
    // All values must be established by the current OS metadata sample.
    exact_foreground: Fact,
    current_focus: Fact,
    ordinary_text: Fact,
    editable: Fact,
    private: Fact,
    address_or_search: Fact,
    excluded_or_elevated: Fact,
}
impl Evidence {
    fn admits(self) -> bool {
        self.exact_foreground == Fact::Yes && self.current_focus == Fact::Yes &&
        self.ordinary_text == Fact::Yes && self.editable == Fact::Yes &&
        self.private == Fact::No && self.address_or_search == Fact::No &&
        self.excluded_or_elevated == Fact::No
    }
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
struct Ticket {
    serial: u64,
    session: u64,
    epoch: u64,
    focus: Focus,
    issued_ms: u64,
}
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
struct Proof { ticket: Ticket, verified_ms: u64 }
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
struct Commit {
    ticket: Ticket,
    revision: u64,
    // These are positions within an independently proved owned edit. The
    // policy does not read or store its contents.
    start: u32,
    end: u32,
}

const MAX_PROOF_MS: u64 = 150;
const MAX_REQUEST_MS: u64 = 250;
const MAX_OWNED_UNITS: u32 = 80;

#[derive(Default)]
struct Gate {
    enabled: bool,
    serial: u64,
    session: u64,
    focus: Option<Focus>,
    requested: Option<Ticket>,
    proof: Option<Proof>,
    revision: u64,
}
impl Gate {
    fn reset(&mut self) {
        self.proof = None;
        self.requested = None;
        // Never allow wrap-around to make a previously issued token current.
        match (self.serial.checked_add(1), self.revision.checked_add(1)) {
            (Some(s), Some(r)) => { self.serial = s; self.revision = r; }
            _ => { self.enabled = false; self.focus = None; }
        }
    }
    fn set_enabled(&mut self, enabled: bool) {
        self.enabled = false;
        self.reset();
        if let Some(session) = self.session.checked_add(1) {
            self.session = session;
            self.enabled = enabled && self.serial != u64::MAX && self.revision != u64::MAX;
        }
    }
    fn observe_focus(&mut self, focus: Option<Focus>) {
        if self.focus != focus { self.reset(); self.focus = focus.filter(|v| v.identified()); }
    }
    fn invalidate(&mut self) { self.reset(); }
    fn request(&mut self, now: u64) -> Option<Ticket> {
        self.reset();
        if !self.enabled { return None; }
        let ticket = Ticket { serial: self.serial, session: self.session, epoch: self.revision, focus: self.focus?, issued_ms: now };
        self.requested = Some(ticket);
        Some(ticket)
    }
    // Unlike request(), a same-field refresh does not revoke a still-fresh
    // earlier proof merely because metadata is being sampled. It does not
    // change the proof's timestamp or its context epoch. A negative result,
    // a focus/layout/session change, invalidation, or expiry still refuses.
    fn refresh(&mut self, now:u64)->Option<Ticket> {
        if !self.enabled{return None}
        let focus=self.focus?;
        let Some(serial)=self.serial.checked_add(1) else {
            self.enabled=false;self.reset();return None
        };
        self.serial=serial;
        let t=Ticket{serial,session:self.session,epoch:self.revision,focus,issued_ms:now};
        self.requested=Some(t);Some(t)
    }
    fn publish(&mut self, ticket: Ticket, sample: Evidence, now: u64) -> bool {
        // Old asynchronous results must not clear or overwrite a newer one.
        if self.requested != Some(ticket) { return false; }
        self.requested = None;
        self.proof = None;
        if !self.enabled || self.session != ticket.session || self.revision != ticket.epoch || self.focus != Some(ticket.focus) ||
            now.checked_sub(ticket.issued_ms).is_none_or(|age| age > MAX_REQUEST_MS) ||
            !sample.admits() { return false; }
        self.proof = Some(Proof { ticket, verified_ms: now });
        true
    }
    fn permit(&self, current: Focus, now: u64) -> bool {
        self.enabled && self.focus == Some(current) &&
            self.proof.is_some_and(|p| p.ticket.focus == current && p.ticket.session == self.session &&
                p.ticket.epoch == self.revision &&
                now.checked_sub(p.verified_ms).is_some_and(|age| age <= MAX_PROOF_MS))
    }
    fn propose(&self, current: Focus, start: u32, end: u32, now: u64) -> Option<Commit> {
        if !self.permit(current, now) || end.checked_sub(start).is_none_or(|n| n == 0 || n > MAX_OWNED_UNITS) { return None; }
        Some(Commit { ticket: self.proof?.ticket, revision: self.revision, start, end })
    }
    fn commit_allowed(&self, plan: Commit, current: Focus, now: u64, exact_range_revalidated: bool) -> bool {
        exact_range_revalidated && self.permit(current, now) && self.proof.is_some_and(|p| p.ticket == plan.ticket) &&
            plan.revision == self.revision
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn focus() -> Focus { Focus { desktop: 1, process: 2, thread: 3, root: 4, element: 5, layout: 6 } }
    fn good() -> Evidence { Evidence {
        exact_foreground: Fact::Yes, current_focus: Fact::Yes, ordinary_text: Fact::Yes, editable: Fact::Yes,
        private: Fact::No, address_or_search: Fact::No, excluded_or_elevated: Fact::No,
    }}
    fn open() -> Gate {
        let mut g=Gate::default();
        g.observe_focus(Some(focus())); g.set_enabled(true);
        let t=g.request(100).unwrap(); assert!(g.publish(t,good(),110)); g
    }
    #[test] fn every_evidence_combination_fails_closed_except_the_one_proven_safe() {
        let choices=[Fact::Yes, Fact::No, Fact::Unknown];
        let mut pass=0;
        for i in 0..3_usize.pow(7) {
            let mut j=i; let mut f=[Fact::Unknown;7];
            for v in &mut f { *v=choices[j%3]; j/=3; }
            let e=Evidence{ exact_foreground:f[0],current_focus:f[1],ordinary_text:f[2],editable:f[3],
                private:f[4],address_or_search:f[5],excluded_or_elevated:f[6]};
            let mut g=Gate::default();g.observe_focus(Some(focus()));g.set_enabled(true);
            let t=g.request(10).unwrap();
            let accepted=g.publish(t,e,11);
            assert_eq!(accepted,e==good());
            assert_eq!(g.permit(focus(),11),accepted);
            if accepted {pass+=1;}
        }
        assert_eq!(pass,1);
    }
    #[test] fn new_proof_not_inherited_on_focus_layout_process_or_session_change() {
        let base=focus();
        for other in [Focus {element:9,..base},Focus{layout:9,..base},Focus{root:9,..base},
                      Focus{thread:9,..base},Focus{process:9,..base},Focus{desktop:9,..base}] {
            let mut g=open(); assert!(g.permit(base,110));
            let plan=g.propose(base,10,16,110).unwrap();
            g.observe_focus(Some(other));
            assert!(!g.permit(other,111));assert!(!g.commit_allowed(plan,other,111,true));
            g.observe_focus(Some(base));assert!(!g.commit_allowed(plan,base,112,true));
        }
        let mut g=open();let plan=g.propose(base,10,16,110).unwrap();
        g.set_enabled(false);g.set_enabled(true);
        assert!(!g.commit_allowed(plan,base,112,true));
    }
    #[test] fn out_of_order_expired_and_clock_regressed_samples_are_rejected() {
        let mut g=Gate::default();g.observe_focus(Some(focus()));g.set_enabled(true);
        let old=g.request(10).unwrap();let fresh=g.request(11).unwrap();
        assert!(!g.publish(old,good(),12));assert!(g.publish(fresh,good(),13));
        assert!(g.permit(focus(),163));assert!(!g.permit(focus(),164));assert!(!g.permit(focus(),12));
        let t=g.request(20).unwrap();assert!(!g.publish(t,good(),271));
        let t=g.request(30).unwrap();assert!(!g.publish(t,good(),29));
    }
    #[test] fn exact_range_fresh_revision_and_bound_are_required_to_commit() {
        let mut g=open();let f=focus();
        for (start,end) in [(0,0),(2,1),(0,81),(u32::MAX,0)] {assert!(g.propose(f,start,end,111).is_none());}
        let p=g.propose(f,3,9,111).unwrap();
        assert!(g.commit_allowed(p,f,112,true));
        assert!(!g.commit_allowed(p,f,112,false));
        g.invalidate();assert!(!g.commit_allowed(p,f,113,true));
        let t=g.request(114).unwrap();assert!(g.publish(t,good(),115));
        assert!(!g.commit_allowed(p,f,115,true));
    }
    #[test] fn paused_unknown_and_missing_identifiers_never_request() {
        let mut g=Gate::default();g.observe_focus(Some(focus()));assert!(g.request(10).is_none());
        g.set_enabled(true);g.observe_focus(None);assert!(g.request(11).is_none());
        g.observe_focus(Some(Focus{element:0,..focus()}));assert!(g.request(12).is_none());
    }
    #[test] fn refresh_never_extends_old_proof_and_a_new_result_invalidates_old_plan() {
        let mut g=open();let f=focus();
        let initial=g.propose(f,0,6,111).unwrap();
        let pending=g.refresh(120).unwrap();
        assert!(g.permit(f,260));assert!(!g.permit(f,261));
        assert!(g.publish(pending,good(),200));
        assert!(g.permit(f,350));assert!(!g.permit(f,351));
        assert!(!g.commit_allowed(initial,f,201,true));
    }
    #[test] fn pending_refresh_is_cancelled_by_negative_evidence_or_focus_drift() {
        let mut g=open();let f=focus();
        let t=g.refresh(120).unwrap();
        let mut bad=good();bad.private=Fact::Unknown;
        assert!(!g.publish(t,bad,121));assert!(!g.permit(f,121));
        let next=g.refresh(122).unwrap();
        g.observe_focus(Some(Focus{element:99,..f}));
        g.observe_focus(Some(f));
        assert!(!g.publish(next,good(),123));assert!(!g.permit(f,123));
    }
    #[test] fn counters_cannot_wrap_to_renew_old_proofs() {
        let mut g=open();g.serial=u64::MAX;g.invalidate();assert!(!g.enabled);assert!(g.request(200).is_none());
        g.set_enabled(true);assert!(!g.enabled);
    }
}


// The research crate alone enables this narrow C ABI. An opaque owned
// handle is confined to the fixture UI thread. No OS calls or text here.
#[cfg(feature="wire")]
mod wire {
    use super::*;
    #[repr(C)]
    #[derive(Clone,Copy)]
    pub struct WireFocus {
        desktop:u64, process:u32, thread:u32, root:u64, element:u64, layout:u64,
    }
    impl From<WireFocus> for Focus {
        fn from(f:WireFocus)->Focus {
            Focus{desktop:f.desktop,process:f.process,thread:f.thread,
                  root:f.root,element:f.element,layout:f.layout}
        }
    }
    pub struct WireGate { gate:Gate, plan:Option<Commit> }
    fn with_gate<T>(p:*mut WireGate, default:T, f:impl FnOnce(&mut WireGate)->T)->T {
        // Caller owns one handle from new, passes it only on its UI thread
        // and never uses it after free. Null is a conservative refusal.
        match unsafe {p.as_mut()} { Some(g)=>f(g),None=>default }
    }
    #[no_mangle] pub extern "C" fn lab_gate_new()->*mut WireGate {
        Box::into_raw(Box::new(WireGate{gate:Gate::default(),plan:None}))
    }
    #[no_mangle] pub unsafe extern "C" fn lab_gate_free(p:*mut WireGate) {
        if !p.is_null() { drop(unsafe{Box::from_raw(p)}); }
    }
    #[no_mangle] pub extern "C" fn lab_gate_enable(p:*mut WireGate, enabled:u8) {
        with_gate(p,(),|g|{g.plan=None;g.gate.set_enabled(enabled==1);});
    }
    #[no_mangle] pub extern "C" fn lab_gate_invalidate(p:*mut WireGate) {
        with_gate(p,(),|g|{g.plan=None;g.gate.invalidate();});
    }
    #[no_mangle] pub extern "C" fn lab_gate_begin(p:*mut WireGate,f:WireFocus,now:u64)->u64 {
        with_gate(p,0,|g|{g.plan=None;g.gate.observe_focus(Some(f.into()));
            g.gate.request(now).map_or(0,|t|t.serial)})
    }
    #[no_mangle] pub extern "C" fn lab_gate_refresh(p:*mut WireGate,f:WireFocus,now:u64)->u64 {
        with_gate(p,0,|g|{g.plan=None;g.gate.observe_focus(Some(f.into()));
            g.gate.refresh(now).map_or(0,|t|t.serial)})
    }
    #[no_mangle] pub extern "C" fn lab_gate_ready(p:*mut WireGate,f:WireFocus,now:u64)->u8 {
        with_gate(p,0,|g|g.gate.permit(f.into(),now) as u8)
    }
    // Two-bit facts: 0 unknown, 1 yes, 2 no; invalid encodings fail closed.
    // The adapter must supply all facts, not just a generic permission flag.
    fn decode(bits:u16)->Option<Evidence> {
        if bits>>14!=0{return None}
        let mut f=[Fact::Unknown;7];
        for (i,v) in f.iter_mut().enumerate(){
            *v=match (bits>>(2*i))&3{0=>Fact::Unknown,1=>Fact::Yes,2=>Fact::No,_=>return None};
        }
        Some(Evidence{exact_foreground:f[0],current_focus:f[1],ordinary_text:f[2],
            editable:f[3],private:f[4],address_or_search:f[5],excluded_or_elevated:f[6]})
    }
    #[no_mangle] pub extern "C" fn lab_gate_publish(p:*mut WireGate,serial:u64,bits:u16,verified:u64)->u8 {
        with_gate(p,0,|g|{
            let Some(t)=g.gate.requested.filter(|x|x.serial==serial) else{return 0};
            let Some(e)=decode(bits) else{g.gate.invalidate();return 0};
            g.gate.publish(t,e,verified) as u8
        })
    }
    #[no_mangle] pub extern "C" fn lab_gate_plan(p:*mut WireGate,f:WireFocus,start:u32,end:u32,now:u64)->u8 {
        with_gate(p,0,|g|{g.plan=g.gate.propose(f.into(),start,end,now);g.plan.is_some() as u8})
    }
    #[no_mangle] pub extern "C" fn lab_gate_commit(p:*mut WireGate,f:WireFocus,start:u32,end:u32,now:u64,exact:u8)->u8 {
        with_gate(p,0,|g|{
            let Some(plan)=g.plan.take() else{return 0};
            (plan.start==start&&plan.end==end&&g.gate.commit_allowed(plan,f.into(),now,exact==1)) as u8
        })
    }
}
