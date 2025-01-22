use std::{
    sync::Once,
    thread,
    time::{Duration, SystemTime},
};

use evdev::Device;

pub(crate) fn init() {
    static ONCE: Once = Once::new();
    ONCE.call_once(|| {
        let _thread = thread::spawn(move || {
            if let Ok(mut device) = Device::open("/dev/input/event0") {
                tracing::info!("recovery thread started");
                let mut press_time = None;
                loop {
                    for ev in device.fetch_events().unwrap() {
                        if ev.event_type() == evdev::EventType::KEY {
                            if ev.kind() == evdev::InputEventKind::Key(evdev::Key::KEY_SPACE) {
                                match ev.value() {
                                    1 => {
                                        //key is pressed
                                        press_time = Some(ev.timestamp());
                                        tracing::info!("key pressed");
                                    }
                                    0 => {
                                        //key is released
                                        tracing::info!("key released");
                                        if let Some(press_time) = press_time {
                                            let duration =
                                                ev.timestamp().duration_since(press_time).unwrap();
                                            if duration.as_millis() > 3000 {
                                                tracing::info!(
                                                    "reboot by recovery key press: {:?}",
                                                    duration
                                                );
                                                //reboot
                                                thread::sleep(Duration::from_secs(1));
                                                let _ = rustix::system::reboot(
                                                    rustix::system::RebootCommand::Restart,
                                                );
                                            }
                                        }
                                        press_time = None;
                                    }
                                    _ => {}
                                }
                            }
                        }
                    }
                }
            }
        });
    });
}
