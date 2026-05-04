#include <iostream>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio.hpp>
#include <vector>


namespace IP = boost::asio::ip;
using TCP = boost::asio::ip::tcp;


class Session : public std::enable_shared_from_this<Session>
{
  TCP::socket socket_;
  std::array <char, 10> buffer_;

private:
  void on_read(boost::system::error_code ec, std::size_t n)
  {
    if (ec) {
      return;
    }

    std::cout << "[on_read]\n";
    std::cout.write(buffer_.data(), n);
    std::cout << "\n";

    boost::asio::async_write(
        socket_,
        boost::asio::buffer("mua"),
        [](boost::system::error_code ec, std::size_t n)
        {


        }
    );



    do_read();
  }

  void do_read()
  {
    boost::asio::async_read(
        socket_,
        boost::asio::buffer(buffer_),
        [self = shared_from_this()] (boost::system::error_code ec, std::size_t n)
        {
          self->on_read(ec, n);
        }
    );
  }

public:
  explicit Session(TCP::socket socket)
    : socket_(std::move(socket)) {}

  void run()
  {
    do_read();
  }
};


class Listener : public std::enable_shared_from_this<Listener>
{
  TCP::acceptor acceptor_;
  TCP::socket socket_;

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
            std::make_shared<Session>(std::move(self->socket_))->run();
            self->do_accept();
        }
    );
  }

public:
  Listener(boost::asio::io_context& ioc, TCP::endpoint endpoint) 
    : acceptor_(ioc), socket_(ioc)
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




int main()
{
  boost::asio::io_context ioc;
  const auto address = IP::make_address("0.0.0.0");
  const unsigned int port = 8080;

  std::make_shared<Listener>(ioc, TCP::endpoint{address, port}) -> run();
  ioc.run();
}
