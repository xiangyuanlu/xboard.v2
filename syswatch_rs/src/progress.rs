use crate::config::{ProgramConfig, APP_CONFIG};
use atomig::{Atom, Atomic};
use dashmap::DashMap;
use once_cell::sync::Lazy;
use parking_lot::Mutex;
use std::{
    collections::HashMap,
    process::{Child, Command, Stdio},
    sync::{atomic::Ordering, Arc},
    thread,
    time::Duration,
};
use sysinfo::{ProcessesToUpdate, System};

#[derive(PartialEq, Atom, Debug)]
#[repr(u8)]
enum ProgressStatus {
    Running = 0,
    Failed,
    Stopped,
}
#[derive(PartialEq, Atom)]
#[repr(u8)]
enum ExpectStatus {
    Running = 0,
    Stopped,
    Restart,
}
struct Progress {
    name: String,
    params: Vec<String>,
    envs: HashMap<String, String>,
    child: Mutex<Option<Child>>,
    status: Atomic<ProgressStatus>,
    expect_status: Atomic<ExpectStatus>,
    keep_alive_url: String,
}

impl Progress {
    fn check(&self) {
        let mut child_lock = self.child.lock();

        match child_lock.as_mut() {
            Some(child) => match child.try_wait() {
                Ok(None) => {
                    let exp_sts = self.expect_status.load(Ordering::Relaxed);
                    match exp_sts {
                        ExpectStatus::Stopped => match child.kill() {
                            Ok(_) => {
                                tracing::info!("try to kill program:{}", self.name);
                            }
                            Err(e) => {
                                tracing::error!("Failed to kill child process: {:?}", e);
                            }
                        },
                        ExpectStatus::Restart => match child.kill() {
                            Ok(_) => {
                                tracing::info!("try to kill program:{}", self.name);
                            }
                            Err(e) => {
                                tracing::error!("Failed to kill child process: {:?}", e);
                            }
                        },
                        _ => {}
                    }
                }
                Ok(Some(status)) => {
                    tracing::info!("program {} exited with status {}", self.name, status);
                    self.status
                        .store(ProgressStatus::Stopped, Ordering::Relaxed);
                    *child_lock = None;

                    let exp_sts = self.expect_status.load(Ordering::Relaxed);
                    match exp_sts {
                        ExpectStatus::Running => {
                            match Command::new(&self.name)
                                .stdin(Stdio::null())
                                .stdout(Stdio::null())
                                .stderr(Stdio::null())
                                .args(&self.params)
                                .envs(&self.envs)
                                .spawn()
                            {
                                Ok(child) => {
                                    self.status
                                        .store(ProgressStatus::Running, Ordering::Relaxed);
                                    tracing::info!(
                                        "program {} restarted,pid:{}",
                                        self.name,
                                        child.id()
                                    );
                                    *child_lock = Some(child);
                                }
                                Err(e) => {
                                    tracing::error!(
                                        "Failed to start program:{}, {:?}",
                                        self.name,
                                        e
                                    );
                                }
                            }
                        }
                        ExpectStatus::Restart => {
                            tracing::info!("try to restart program:{}", self.name);
                            self.expect_status
                                .store(ExpectStatus::Running, Ordering::Relaxed);
                        }
                        _ => {}
                    }
                }
                Err(e) => {
                    tracing::error!("Failed to wait for child: {:?}", e);
                }
            },
            None => {
                let exp_sts = self.expect_status.load(Ordering::Relaxed);
                match exp_sts {
                    ExpectStatus::Running => {
                        match Command::new(&self.name)
                            .stdin(Stdio::null())
                            .stdout(Stdio::null())
                            .stderr(Stdio::null())
                            .args(&self.params)
                            .envs(&self.envs)
                            .spawn()
                        {
                            Ok(child) => {
                                self.status
                                    .store(ProgressStatus::Running, Ordering::Relaxed);
                                tracing::info!(
                                    "program {} restarted,pid:{}",
                                    self.name,
                                    child.id()
                                );
                                *child_lock = Some(child);
                            }
                            Err(e) => {
                                tracing::error!("Failed to start program:{}, {:?}", self.name, e);
                            }
                        }
                    }
                    ExpectStatus::Restart => {
                        tracing::info!("try to restart program:{}", self.name);
                        self.expect_status
                            .store(ExpectStatus::Running, Ordering::Relaxed);
                    }
                    _ => {}
                }
            }
        }
    }
}

fn kill_process(name: &str) -> anyhow::Result<()> {
    for proc in procfs::process::all_processes()? {
        if let Ok(proc) = proc {
            if let Ok(cmdline) = proc.cmdline() {
                if cmdline.get(0).unwrap_or(&"".to_string()).ends_with(name) {
                    match nix::sys::signal::kill(
                        nix::unistd::Pid::from_raw(proc.pid),
                        nix::sys::signal::SIGKILL,
                    ) {
                        Ok(_) => {
                            tracing::info!("Killed process {},pid:{}", name, proc.pid());
                        }
                        Err(e) => {
                            tracing::warn!("can not kill pid: {} ,{:?}", proc.pid, e);
                        }
                    }
                }
            }
        }
    }
    Ok(())
}
impl From<&ProgramConfig> for Progress {
    fn from(config: &ProgramConfig) -> Self {
        if let Err(e) = kill_process(&config.name) {
            tracing::error!("Failed to kill process: {}", e);
        }

        let envs = config
            .env
            .iter()
            .map(|value| {
                let (key, value) = value.split_once('=').unwrap_or((value, ""));
                (key.to_string(), value.to_string())
            })
            .collect::<HashMap<String, String>>();

        // Start the program
        let name = config.path.clone();
        let params = config.param.clone();
        let envs = envs.clone();
        let keep_alive_url = config.keep_alive_url.clone();
        match Command::new(&config.path)
            .stdin(Stdio::null())
            .stdout(Stdio::null())
            .stderr(Stdio::null())
            .args(&params)
            .envs(&envs)
            .spawn()
        {
            Ok(child) => {
                tracing::info!("program {} started,pid:{}", config.name, child.id());
                Self {
                    name,
                    params,
                    envs,
                    child: Mutex::new(Some(child)),
                    status: Atomic::new(ProgressStatus::Running),
                    expect_status: Atomic::new(ExpectStatus::Running),
                    keep_alive_url,
                }
            }
            Err(e) => {
                tracing::error!("Failed to start program: {:?}", e);
                Self {
                    name,
                    params,
                    envs,
                    child: Mutex::new(None),
                    status: Atomic::new(ProgressStatus::Failed),
                    expect_status: Atomic::new(ExpectStatus::Running),
                    keep_alive_url,
                }
            }
        }
    }
}

pub struct ProgressManager {
    progress: Arc<DashMap<String, Progress>>,

    status_check_thread: Option<thread::JoinHandle<()>>,
    keep_alive_thread: Option<thread::JoinHandle<()>>,
}

#[tokio::main(flavor = "current_thread")]
async fn keep_alive(progress: Arc<DashMap<String, Progress>>) {
    let http_client = reqwest::Client::new();
    loop {
        tokio::time::sleep(Duration::from_secs(30)).await;
        for item in progress.iter() {
            let progress = item.value();
            if progress.keep_alive_url.is_empty() {
                continue;
            }
            if progress.status.load(Ordering::Relaxed) != ProgressStatus::Running {
                continue;
            }
            // get urt if status is 200,with timeout 10s
            if let Ok(response) = http_client
                .get(&progress.keep_alive_url)
                .timeout(Duration::from_secs(10))
                .send()
                .await
            {
                if response.status().is_success() {
                    tracing::debug!("program {} keep alive success", progress.name);
                } else {
                    tracing::error!("program {} keep alive failed", progress.name);
                    if progress.expect_status.load(Ordering::Relaxed) == ExpectStatus::Running {
                        progress
                            .expect_status
                            .store(ExpectStatus::Restart, Ordering::Relaxed);
                    }
                }
            }
        }
    }
}
impl ProgressManager {
    fn new() -> Self {
        let progress = APP_CONFIG
            .program
            .iter()
            .map(|p| (p.name.clone(), Progress::from(p)))
            .collect::<DashMap<String, Progress>>();
        let progress = Arc::new(progress);
        let status_check_thread = thread::spawn({
            let progress = progress.clone();
            move || loop {
                for item in progress.iter() {
                    item.value().check();
                }
                thread::sleep(Duration::from_secs(1));
            }
        });

        let keep_alive_thread = thread::spawn({
            let progress = progress.clone();
            move || {
                keep_alive(progress);
            }
        });
        Self {
            progress,
            status_check_thread: Some(status_check_thread),
            keep_alive_thread: Some(keep_alive_thread),
        }
    }

    pub(crate) fn action(&self, name: &str, action: &str) -> Option<String> {
        tracing::info!("program:{}, action:{}", name, action);
        match action {
            "status" => {
                let mut result = String::new();
                if name == "all" {
                    for item in self.progress.iter() {
                        result.push_str(&format!(
                            "{}:{:?}\n",
                            item.key(),
                            item.value().status.load(Ordering::Relaxed)
                        ));
                    }
                } else if let Some(progress) = self.progress.get(name) {
                    result.push_str(&format!(
                        "{}:{:?}\n",
                        name,
                        progress.status.load(Ordering::Relaxed)
                    ));
                }
                return Some(result);
            }
            "start" => {
                if name == "all" {
                    for item in self.progress.iter() {
                        item.value()
                            .expect_status
                            .store(ExpectStatus::Running, Ordering::Relaxed);
                    }
                } else if let Some(progress) = self.progress.get_mut(name) {
                    progress
                        .expect_status
                        .store(ExpectStatus::Running, Ordering::Relaxed);
                }
            }
            "stop" => {
                if name == "all" {
                    for item in self.progress.iter() {
                        item.value()
                            .expect_status
                            .store(ExpectStatus::Stopped, Ordering::Relaxed);
                    }
                } else if let Some(progress) = self.progress.get_mut(name) {
                    progress
                        .expect_status
                        .store(ExpectStatus::Stopped, Ordering::Relaxed);
                }
            }
            "restart" => {
                if name == "all" {
                    for item in self.progress.iter() {
                        item.value()
                            .expect_status
                            .store(ExpectStatus::Restart, Ordering::Relaxed);
                    }
                } else if let Some(progress) = self.progress.get_mut(name) {
                    progress
                        .expect_status
                        .store(ExpectStatus::Restart, Ordering::Relaxed);
                }
            }
            _ => {}
        }
        None
    }
}

pub static APP_MANAGER: Lazy<ProgressManager> = Lazy::new(ProgressManager::new);
