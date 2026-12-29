#![no_std]
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::weapon::style::{self, Style, StyleRegistry, action::Actions};

include!("identity.rs");
static READY: AtomicBool = AtomicBool::new(false);
static REGISTERED: AtomicBool = AtomicBool::new(false);

// No private SDK action slots. These styles use the original weapon table
// and hand non-owned actions back to GU, including other SDK styles.
static STYLE: Style = Style {
    id: ID,
    weapon: KIND as u32,
    independent: true,
    art_slots: ARTS,
    controls: None,
    actions: Actions::new(0),
    encode: None,
    decode: None,
    commands: None,
    request: None,
    guard: None,
};

unsafe extern "C" {
    fn coop_init() -> u32;
    fn coop_update();
    fn coop_render();
    fn coop_editor();
}

#[unsafe(no_mangle)]
pub extern "C" fn coop_selected() -> u32 {
    u32::from(READY.load(Ordering::Acquire) && style::selected(KIND) == Some(ID))
}

#[forge::entry]
fn main() {
    style::registry::when_ready(install);
}

extern "C" fn install() {
    let Some(registry) = StyleRegistry::current() else {
        forge::log::prelude::warn!("{} style registry unavailable", LABEL);
        return;
    };
    if REGISTERED.swap(true, Ordering::AcqRel) {
        return;
    }
    if let Err(e) = registry.register(&STYLE, NAME, HELP) {
        forge::log::prelude::warn!("{} rejected {}: {:?}", LABEL, ID, e);
        return;
    }
    let ok = unsafe { coop_init() } != 0;
    READY.store(ok, Ordering::Release);
    forge::log::prelude::info!("{} SDK style {} w{} ready={}", LABEL, ID, KIND, ok);
}

static LAST: AtomicBool = AtomicBool::new(false);

#[unsafe(no_mangle)]
pub extern "C" fn forge_onUpdate(_dt: f32) {
    if READY.load(Ordering::Acquire) {
        let active = coop_selected() != 0;
        if LAST.swap(active, Ordering::Relaxed) != active {
            forge::log::prelude::info!("{} selected={}", LABEL, active);
        }
        // Every core has to release its previous state on deselection.
        unsafe { coop_update() }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn forge_onImGuiFreeRender() {
    if READY.load(Ordering::Acquire) { unsafe { coop_render() } }
}

#[unsafe(no_mangle)]
pub extern "C" fn forge_onImGuiRender() {
    if READY.load(Ordering::Acquire) { unsafe { coop_editor() } }
}
