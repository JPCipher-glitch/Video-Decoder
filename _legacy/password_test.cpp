#include <boost/asio.hpp>

#include <random>
#include <iostream>
#include <string>

using namespace boost::asio;
using tcp = ip::tcp;

int main()
{
    io_context context;
    tcp::acceptor acceptor(context, tcp::endpoint(tcp::v4(), 9666));

    const std::string secret = "I L0VE NINE-SOLS 67";

    tcp::socket socket(context);
    acceptor.accept(socket);

    // Génération du challenge
    std::random_device rd;
    std::string nonce = std::to_string(rd()) + std::to_string(rd());

    // Envoi du challenge
    write(socket, buffer(nonce));

    // Réception du HMAC
    std::vector<unsigned char> received(32);
    read(socket, buffer(received));

    // Vérification
    auto expected = generateHMAC(secret, nonce);

    if (CRYPTO_memcmp(received.data(), expected.data(), expected.size()) == 0)
    {
        std::cout << "Client authentifie !\n";
    }
    else
    {
        std::cout << "Client refuse !\n";
        socket.close();
    }

    return 0;
}