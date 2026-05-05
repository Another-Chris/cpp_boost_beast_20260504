#include "boost/asio/io_context.hpp"
#include <iostream>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio.hpp>
#include <vector>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>


namespace IP = boost::asio::ip;
namespace beast = boost::beast;

using TCP = boost::asio::ip::tcp;


class Session : public std::enable_shared_from_this<Session>
{
  TCP::socket socket_;
  // [TODO] next: how does this buffer_ work. 
  // does it store the data of this session? 
  // do we need to use it, or beast put things to req already
  beast::flat_buffer buffer_;
  beast::http::request<beast::http::string_body> req_;
  boost::asio::any_io_executor async_executor_;
  boost::asio::io_context& ioc_;

private:

  void close_socket()
  {
    std::cout << "[Session][close_socket]\n";
    boost::system::error_code ec;
    socket_.shutdown(TCP::socket::shutdown_send, ec);
  }

  void on_write(boost::system::error_code ec, std::size_t n) 
  {
    std::cout << "[Session][on_write]\n";
    if (ec) {
      return;
    }
    close_socket();
    register_one_session_handler();
  }



  void send_response()
  {
    auto res = std::make_shared<beast::http::response<beast::http::string_body>>();
    res->version(req_.version());
    res->keep_alive(false);
    res->body() = "hello";
    res->prepare_payload();

    beast::http::async_write(
        socket_,
        *res,
        [self=shared_from_this(), res] (boost::system::error_code ec, std::size_t n) {
          self->on_write(ec, n);
        }
    );

  }

  void on_read(boost::system::error_code ec, std::size_t n)
  {
    std::cout << "[Session][on_read]\n";
    if (ec) {
      return;
    }

    if (req_.target() == "/sleep") {
      boost::asio::post(async_executor_, [self=shared_from_this()] {
          std::this_thread::sleep_for(std::chrono::seconds(10));
          self->send_response();
      });

    } else {
      send_response();
    }
  }

  void register_one_session_handler()
  {
    std::cout << "[Session][register_one_session_handler]\n";
    boost::beast::http::async_read(
        socket_,
        buffer_,
        req_,
        beast::bind_front_handler(&Session::on_read, shared_from_this())
    );
  }

public:
  explicit Session(TCP::socket socket, boost::asio::any_io_executor executor, boost::asio::io_context& ioc)
    : socket_(std::move(socket)) ,async_executor_(executor), ioc_(ioc)
  {}

  void run()
  {
    register_one_session_handler();
  }
};


class Listener : public std::enable_shared_from_this<Listener>
{
  TCP::acceptor acceptor_;
  TCP::socket socket_;
  boost::asio::any_io_executor executor_;
  boost::asio::io_context& ioc_;



private:
  void do_accept()
  {
    // yeah let's play with TCP a bit
    acceptor_.async_accept(
        socket_,
        [self = shared_from_this()] (boost::system::error_code ec)
        {
          if (!ec) {
            std::cout << "do_accept!\n";
            auto remote = self->socket_.remote_endpoint();
            auto local  = self->socket_.local_endpoint();

            std::cout
                << "accepted connection"
                << " remote=" << remote.address().to_string() << ":" << remote.port()
                << " local="  << local.address().to_string()  << ":" << local.port()
                << "\n";
            }
            std::make_shared<Session>(std::move(self->socket_), self->executor_, self->ioc_)->run();
            self->do_accept();
        }
    );
  }

public:
  Listener(boost::asio::io_context& ioc, TCP::endpoint endpoint, boost::asio::any_io_executor executor) 
    : acceptor_(ioc), socket_(ioc), executor_(executor), ioc_(ioc)
  {
    boost::system::error_code ec;
    acceptor_.open(endpoint.protocol(), ec);
    acceptor_.set_option(boost::asio::socket_base::reuse_address(true), ec);
    acceptor_.bind(endpoint, ec);
    acceptor_.listen(boost::asio::socket_base::max_listen_connections, ec);
  }

  void run()
  {
    do_accept();
  }
};



std::thread spawn_server(unsigned short port, boost::asio::any_io_executor executor)
{
  auto ioc = std::make_shared<boost::asio::io_context>();
  const auto address = IP::make_address("0.0.0.0");

  std::make_shared<Listener>(*ioc, TCP::endpoint{address, port}, executor) -> run();

  return std::thread([ioc, port] {
    std::cout << "server running at " << port << "\n";
    ioc->run();
  });



}



int main()
{
  boost::asio::thread_pool pool(4);
  auto t1 = spawn_server(8080, pool.get_executor());
  auto t2 = spawn_server(8090, pool.get_executor());
  t1.join();
  t2.join();
}
