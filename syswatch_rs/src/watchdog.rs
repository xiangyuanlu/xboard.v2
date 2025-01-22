use std::{
    path::PathBuf,
    sync::atomic::{AtomicBool, AtomicU32},
    thread::{self, JoinHandle},
    time::Duration,
};

use once_cell::sync::OnceCell;
use procfs::process::FDTarget;
use thread_priority::{set_current_thread_priority, ThreadPriority};
use watchdog_device::Watchdog;

use crate::config;

pub(crate) static WATCHDOG_TIMEOUT: AtomicU32 = AtomicU32::new(15);
pub(crate) static WATCHDOG_RUNNING: AtomicBool = AtomicBool::new(false);
pub(crate) static WATCHDOG_ENABLED: AtomicBool = AtomicBool::new(false);

fn kill_watchdog() -> anyhow::Result<()> {
    // Iterate over all processes
    for proc in procfs::process::all_processes()? {
        if let Ok(proc) = proc {
            // Access the process's file descriptors
            if let Ok(fds) = proc.fd() {
                for fd in fds {
                    if let Ok(fd) = fd {
                        // Read the symbolic link to find the file path
                        if let FDTarget::Path(path) = fd.target {
                            if path == PathBuf::from("/dev/watchdog") {
                                // proc.pid()
                                match nix::sys::signal::kill(
                                    nix::unistd::Pid::from_raw(proc.pid),
                                    nix::sys::signal::SIGKILL,
                                ) {
                                    Ok(_) => {
                                        tracing::warn!("kill pid: {} ", proc.pid);
                                        thread::sleep(Duration::from_millis(1000));
                                    }
                                    Err(e) => {
                                        tracing::warn!("can not kill pid: {} ,{:?}", proc.pid, e);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    anyhow::Ok(())
}
pub(crate) fn start() {
    static INSTANCE: OnceCell<JoinHandle<anyhow::Result<()>>> = OnceCell::new();
    INSTANCE.get_or_init(|| {
        thread::spawn(|| -> anyhow::Result<()> {
            let _ = set_current_thread_priority(ThreadPriority::Max);

            WATCHDOG_TIMEOUT.store(
                config::APP_CONFIG.watchdog.timeout,
                std::sync::atomic::Ordering::SeqCst,
            );
            WATCHDOG_ENABLED.store(
                config::APP_CONFIG.watchdog.enable,
                std::sync::atomic::Ordering::SeqCst,
            );
            if config::APP_CONFIG.watchdog.enable {
                let _ = kill_watchdog();
                let mut wd = Watchdog::new()?;
                wd.set_timeout(config::APP_CONFIG.watchdog.timeout as i32)?;
                WATCHDOG_RUNNING.store(true, std::sync::atomic::Ordering::SeqCst);
                loop {
                    if WATCHDOG_RUNNING.load(std::sync::atomic::Ordering::SeqCst) {
                        match wd.keep_alive() {
                            Ok(_) => {
                                tracing::trace!("kick dog..");
                            }
                            Err(e) => {
                                tracing::error!("kick dog error: {:?}", e);
                                break;
                            }
                        }
                    }

                    thread::sleep(Duration::from_secs(config::APP_CONFIG.watchdog.kick as u64));
                }
            }
            WATCHDOG_RUNNING.store(false, std::sync::atomic::Ordering::SeqCst);
            anyhow::Ok(())
        })
    });
}
