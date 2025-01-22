mod api;
mod config;
mod progress;
mod recovery;
mod watchdog;

use anyhow::Context;
use clap::Parser;
use progress::APP_MANAGER;
use std::{env, path::PathBuf, process::Stdio, time::Duration};
use time::macros::format_description;

use tokio::process::Command;
use tracing_appender::rolling::Rotation;
use tracing_subscriber::{fmt::time::OffsetTime, layer::SubscriberExt, util::SubscriberInitExt};

///program to manage the xweb and xboard etc.
#[derive(Parser, Debug)]
#[command(version, about, long_about = None)]
struct Args {
    /// Name of the config file
    #[arg(short, long)]
    profile: Option<String>,

    /// Monitor the program
    #[arg(short, long, default_value_t = false)]
    monitor: bool,

    /// Get the status of the program
    #[arg(long)]
    status: Option<String>,

    /// Restart the program
    #[arg(long)]
    restart: Option<String>,

    /// Start the program
    #[arg(long)]
    start: Option<String>,

    /// Stop the program
    #[arg(long)]
    stop: Option<String>,
}

#[tokio::main]
async fn main() -> anyhow::Result<()> {
    let args = Args::parse();

    if args.monitor {
        log_init();
        watchdog::start();
        recovery::init();
        tracing::info!("syswatch started");
        APP_MANAGER.action("all", "start");
        let listener = tokio::net::TcpListener::bind(format!(
            "{}:{}",
            config::APP_CONFIG.api.ip,
            config::APP_CONFIG.api.port
        ))
        .await
        .context(format!(
            "Failed to bind to port {}",
            config::APP_CONFIG.api.port
        ))?;
        axum::serve(listener, api::router()).await.context(format!(
            "Failed to serve on port {}",
            config::APP_CONFIG.api.port
        ))?;
    } else if args.profile.is_some() {
        loop {
            let name = env::current_exe().unwrap();
            if let Ok(mut child) = Command::new(name)
                .stdin(Stdio::null())
                .stdout(Stdio::null())
                .stderr(Stdio::null())
                .args(&["--monitor"])
                .spawn()
            {
                if let Ok(sts) = child.wait().await {
                    println!("{}", sts);
                }
            }
            tokio::time::sleep(Duration::from_secs(1)).await;
        }
    } else {
        if let Some(app_name) = args.start {
            api::client_action(&app_name, "start").await;
        } else if let Some(app_name) = args.stop {
            api::client_action(&app_name, "stop").await;
        } else if let Some(app_name) = args.restart {
            api::client_action(&app_name, "restart").await;
        } else if let Some(app_name) = args.status {
            api::client_action(&app_name, "status").await;
        }
    }

    Ok(())
}

fn log_init() {
    let path = &config::APP_CONFIG.log.path;
    let full_path = if path.starts_with('.') {
        let dir = env::current_exe().unwrap();

        dir.parent().unwrap().join(path).to_path_buf()
    } else {
        PathBuf::from(path)
    };
    let time_format =
        format_description!("[year]-[month]-[day]T[hour]:[minute]:[second].[subsecond digits:3]");
    let timer = OffsetTime::new(time::UtcOffset::from_hms(8, 0, 0).unwrap(), time_format);
    let log_console = tracing_subscriber::fmt::layer()
        .with_line_number(true)
        .with_timer(timer.clone())
        .with_ansi(true);
    let file_appender = tracing_appender::rolling::RollingFileAppender::builder()
        .max_log_files(config::APP_CONFIG.log.file_num)
        .rotation(Rotation::DAILY)
        .filename_prefix("syswatch")
        .filename_suffix("log")
        .build(full_path)
        .unwrap();
    let log_file = tracing_subscriber::fmt::layer()
        .with_ansi(false)
        .with_line_number(true)
        .with_writer(file_appender)
        .with_timer(timer);
    // Create a filter with an initial level
    let filter = tracing_subscriber::EnvFilter::new(&config::APP_CONFIG.log.filter);

    let _ = tracing_subscriber::registry()
        .with(log_console)
        .with(log_file)
        .with(filter)
        .try_init();
}
