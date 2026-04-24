#pragma once

#include "cinatra/http_client.hpp"

using cinatra::context;
using cinatra::http_method;
using cinatra::TWO_CRCF;
using cinatra::uri_t;

namespace xbrother {
namespace xboard {
class c_http_client : public std::enable_shared_from_this<c_http_client> {
 public:
  c_http_client(boost::asio::io_service &ios)
      : ios_(ios), resolver_(ios), socket_(ios), timer_(ios) {
    future_ = read_close_finished_.get_future();
  }

  ~c_http_client() { close(); }

  std::string dec2hex(int i) {
    std::stringstream ioss;
    std::string s_temp;
    ioss << std::hex << i;
    ioss >> s_temp;
    return s_temp;
  }

  std::pair<bool, uri_t> get_uri(const std::string &uri) {
    uri_t u;
    if (!u.parse_from(uri.data())) {
      if (u.schema.empty()) return {false, {}};

      auto new_uri = cinatra::url_encode(uri);

      if (!u.parse_from(new_uri.data())) {
        return {false, {}};
      }
    }
    return {true, u};
  }

  void AddHeader(std::string key, std::string value) {
    headers_.emplace_back(std::move(key), std::move(value));
  }

  bool Open(const std::string &uri) {
    sync_ = true;
    if (!chunked_result_.empty()) {
      chunked_result_.clear();
    }
    auto [r, u] = get_uri(uri);
    if (!r) {
      return false;
    }

    mpromise_ = std::make_shared<std::promise<boost::system::error_code>>();
    context ctx(u, http_method::POST, "");
    async_connect(ctx);

    auto future = mpromise_->get_future();
    auto status = future.wait_for(std::chrono::seconds(3));
    in_progress_ = false;

    if (status == std::future_status::timeout) {
      mpromise_ = nullptr;
      cancel_and_close();
      return false;
    }
    mpromise_ = nullptr;
    auto result = future.get();

    std::string headerstr =
        "POST " + ctx.path + " HTTP/1.1\r\nHost: " + ctx.host + "\r\n";
    for (auto &pair : headers_) {
      headerstr += pair.first + ": " + pair.second + "\r\n";
    }
    headerstr += "\r\n";
    return SendMsg(headerstr);
  }

  bool SenChunk(const std::string &data) {
    std::string msg = dec2hex(data.size()) + "\r\n" + data + "\r\n";
    return SendMsg(msg);
  }

  bool SendMsg(const std::string &msg) {
    mpromise_ = std::make_shared<std::promise<boost::system::error_code>>();
    async_write(msg, [this, self = shared_from_this()](
                         const boost::system::error_code &ec, const size_t) {
      if (mpromise_) {
        mpromise_->set_value(ec);
      }
      if (ec) {
        close();
        return;
      }
    });
    auto future = mpromise_->get_future();
    auto status = future.wait_for(std::chrono::seconds(3));
    in_progress_ = false;
    mpromise_ = nullptr;

    if (status == std::future_status::timeout) {
      cancel_and_close();
      return false;
    }
    auto result = future.get();
    if (result.value() != 0) {
      return false;
    }

    return true;
  }

  void close(const std::string &md5) {
    std::string t = "0\r\nContent-MD5: " + md5 + "\r\n\r\n";
    SendMsg(t);
    close();
  }

  void close(bool close_ssl = true) {
    boost::system::error_code ec;
    resolver_.cancel();
    timer_.cancel(ec);
    has_connected_ = false;
    if (socket_.is_open()) {
      socket_.shutdown(boost::asio::ip::tcp::socket::shutdown_both, ec);
      socket_.close(ec);
    }
  }

 private:
  template <typename Handler>
  void async_write(const std::string &msg, Handler handler) {
    boost::asio::async_write(socket_, boost::asio::buffer(msg),
                             std::move(handler));
  }

  void do_read() {
    reset_timer();
    async_read_until(TWO_CRCF,
                     [this, self = shared_from_this()](auto ec, size_t size) {
                       cancel_timer();
                       if (!ec) {
                         // std::cout << "do_read ec:" << ec << " size:" << size
                         // << std::endl;
                       } else {
                         if (mpromise_) {
                           mpromise_->set_value(ec);
                         }
                         close();
                       }
                     });
  }

  void reset_timer() {
    if (timeout_seconds_ == 0 || promise_) {
      return;
    }

    auto self(this->shared_from_this());
    timer_.expires_from_now(std::chrono::seconds(timeout_seconds_));
    timer_.async_wait([this, self](const boost::system::error_code &ec) {
      if (ec || sync_) {
        return;
      }

      close(false);  // don't close ssl now, close ssl when read/write error
      if (download_file_) {
        download_file_->close();
      }
    });
  }

  void cancel_timer() {
    if (!cb_) {
      return;  // just for async request
    }

    if (timeout_seconds_ == 0 || promise_) {
      return;
    }

    timer_.cancel();
  }

  void cancel_and_close() {
    boost::system::error_code ec;
    resolver_.cancel();
    timer_.cancel(ec);
    if (socket_.is_open()) {
      socket_.shutdown(boost::asio::ip::tcp::socket::shutdown_both, ec);
      socket_.close(ec);
    }
    has_connected_ = false;
  }

  void async_connect(context ctx) {
    reset_timer();
    boost::asio::ip::tcp::resolver::query query(ctx.host, ctx.port);
    resolver_.async_resolve(
        query, [this, self = this->shared_from_this(), ctx = std::move(ctx)](
                   boost::system::error_code ec,
                   const boost::asio::ip::tcp::resolver::iterator &it) {
          if (ec || !socket_.is_open()) {
            if (mpromise_) {
              mpromise_->set_value(ec ? ec : boost::asio::error::operation_aborted);
            }
            return;
          }

          boost::asio::async_connect(
              socket_, it,
              [this, self = shared_from_this(), ctx = std::move(ctx)](
                  boost::system::error_code ec,
                  const boost::asio::ip::tcp::resolver::iterator &) {
                cancel_timer();
                if (ec || !socket_.is_open()) {
                  if (mpromise_) {
                    mpromise_->set_value(ec ? ec : boost::asio::error::operation_aborted);
                  }
                  close();
                  return;
                }
                has_connected_ = true;
                boost::system::error_code error_ignored;
                socket_.set_option(boost::asio::ip::tcp::no_delay(true),
                                   error_ignored);
                do_read();
                if (mpromise_) {
                  mpromise_->set_value(ec);
                }
              });
        });
  }

  template <typename Handler>
  void async_read_until(const std::string &delim, Handler handler) {
    boost::asio::async_read_until(socket_, read_buf_, delim,
                                  std::move(handler));
  }

 private:
  std::atomic_bool has_connected_ = false;
  cinatra::callback_t cb_;
  std::atomic_bool in_progress_ = false;

  boost::asio::io_service &ios_;
  boost::asio::ip::tcp::resolver resolver_;
  boost::asio::ip::tcp::socket socket_;

  boost::asio::steady_timer timer_;
  std::size_t timeout_seconds_ = 60;
  boost::asio::streambuf read_buf_;

  cinatra::http_parser parser_;
  std::vector<std::pair<std::string, std::string>> copy_headers_;
  std::string header_str_;
  std::vector<std::pair<std::string, std::string>> headers_;
  cinatra::req_content_type req_content_type_ = cinatra::req_content_type::json;

  std::string write_msg_;

  std::string chunked_result_;
  std::shared_ptr<std::ofstream> download_file_ = nullptr;
  std::function<void(boost::system::error_code, std::string_view)> on_chunk_ =
      nullptr;

  std::string multipart_str_;
  size_t start_;

  std::string last_domain_;
  std::promise<bool> read_close_finished_;
  std::future<bool> future_;

  std::shared_ptr<std::promise<cinatra::response_data>> promise_ = nullptr;
  std::shared_ptr<std::promise<boost::system::error_code>> mpromise_ = nullptr;
  std::weak_ptr<std::promise<cinatra::response_data>> weak_;
  bool sync_ = false;
};

class c_client_factory {
 public:
  static c_client_factory &instance() {
    static c_client_factory instance;
    return instance;
  }

  template <typename... Args>
  auto new_client(Args &&...args) {
    return std::make_shared<c_http_client>(ios_, std::forward<Args>(args)...);
  }

  void run() { ios_.run(); }

  void stop() { ios_.stop(); }

 private:
  c_client_factory() : work_(ios_) {
    thd_ = std::make_shared<std::thread>([this] { ios_.run(); });
  }

  ~c_client_factory() {
    ios_.stop();
    thd_->join();
  }

  c_client_factory(const c_client_factory &) = delete;
  c_client_factory &operator=(const c_client_factory &) = delete;
  c_client_factory(c_client_factory &&) = delete;
  c_client_factory &operator=(c_client_factory &&) = delete;

  boost::asio::io_service ios_;
  boost::asio::io_service::work work_;
  std::shared_ptr<std::thread> thd_;
};
}  // namespace xboard
}  // namespace xbrother