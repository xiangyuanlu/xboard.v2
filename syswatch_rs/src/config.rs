use once_cell::sync::Lazy;
use serde::Deserialize;

#[derive(Debug, Deserialize)]
pub(crate) struct Config {
    pub(crate) watchdog: WatchdogConfig,
    pub(crate) log: LogConfig,
    pub(crate) api: ApiConfig,
    pub(crate) program: Vec<ProgramConfig>,
}

#[derive(Debug, Deserialize)]
pub(crate) struct LogConfig {
    pub(crate) file_num: usize,
    pub(crate) path: String,
    pub(crate) filter: String,
}

#[derive(Debug, Deserialize)]
pub(crate) struct WatchdogConfig {
    pub(crate) enable: bool,
    pub(crate) timeout: u32,
    pub(crate) kick: u32,
}

#[derive(Debug, Deserialize)]
pub(crate) struct ApiConfig {
    pub(crate) ip: String,
    pub(crate) port: u16,
}

#[derive(Debug, Deserialize)]
pub(crate) struct ProgramConfig {
    pub(crate) name: String,
    pub(crate) path: String,
    pub(crate) env: Vec<String>,
    pub(crate) param: Vec<String>,
    pub(crate) keep_alive_url: String,
}

static DEFAULT_CONFIG: &str = include_str!("config.toml");

impl Default for Config {
    fn default() -> Self {
        toml::from_str(DEFAULT_CONFIG).unwrap()
    }
}

pub(crate) static APP_CONFIG: Lazy<Config> = Lazy::new(|| {
    //get app exe path
    let exe_path = std::env::current_exe().unwrap();
    let exe_dir = exe_path.parent().unwrap();

    //get app config path
    let config_path = exe_dir.join("config.toml");

    // Attempt to load and deserialize the config
    match std::fs::read_to_string(&config_path) {
        Ok(config_str) => toml::from_str(&config_str).unwrap_or_else(|_| {
            write_default_config(&config_path);
            Default::default()
        }),
        Err(_) => {
            write_default_config(&config_path);
            Default::default()
        }
    }
});

fn write_default_config(path: &std::path::Path) {
    std::fs::write(path, DEFAULT_CONFIG).expect("Unable to write default config");
}
