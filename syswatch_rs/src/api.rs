use axum::{routing::post, Json, Router};
use serde::{Deserialize, Serialize};

use crate::{config::APP_CONFIG, progress::APP_MANAGER};

#[derive(Debug, Serialize, Deserialize)]
pub struct MonitorRequest {
    name: String,
    status: String,
}

pub fn router() -> Router {
    Router::new().route("/api/v1/monitor", post(handler))
}

async fn handler(Json(body): Json<MonitorRequest>) -> Json<serde_json::Value> {
    match body.status.as_str() {
        "start" | "restart" | "stop" | "status" => {
            let result = APP_MANAGER.action(&body.name, &body.status);
            Json(serde_json::json!({
                "error": 0,
                "message": result.unwrap_or("Success".to_string())
            }))
        }
        _ => Json(serde_json::json!({
            "error": 1,
            "message": "Invalid action"
        })),
    }
}

pub async fn client_action(name: &str, action: &str) {
    let client = reqwest::Client::new();
    // Set timeout to 1 second
    let response = client
        .post(format!(
            "http://{}:{}/api/v1/monitor",
            APP_CONFIG.api.ip, APP_CONFIG.api.port
        ))
        .json(&MonitorRequest {
            name: name.to_string(),
            status: action.to_string(),
        })
        .timeout(std::time::Duration::from_secs(1))
        .send()
        .await;
    if let Ok(rsp) = response {
        println!("{}", rsp.text().await.unwrap());
    }
}
