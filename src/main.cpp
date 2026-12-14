#include <string>
#include <cerrno>
#include <cstdio>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <trader/config.hpp>
#include <trader/analyzer.hpp>
#include <trader/log.hpp>
#include <trader/trader.hpp>

#include <kitepp.hpp>

using namespace std;

typedef int(*cmdfunc)(std::any);
cmdfunc vtable[256]{};

std::vector<Trader> traders;
Analyzer analyzer = Analyzer();

bool keep_running=true;

int placeord(std::any value) {

    for(auto& trader : traders) {
        for (auto& order : trader.orders) {
            int result = trader.place_order(order);
            if (result == 1) {
                std::cout << "Order placed successfully for " << order.tradingsymbol << "\n";
            } else {
                std::cout << "Failed to place order for " << order.tradingsymbol << "\n";
                return -1;
            }
        }
    }
    return 0;
}

int initkite(string apikey, string apisecret) {}

int filterstocks(std::any filterids) {
    return analyzer.filterstocks(filterids) ? 1 : 0;
}

int startcluster(std::any value) {
    
    int val=std::any_cast<int>(value);
    if(val==1) {
        int count=0;
        while(count<4) {
            if(count==0) traders.emplace_back(Trader(cfg.apikey, cfg.apisecret, true));
            else traders.emplace_back(Trader(cfg.apikey, cfg.apisecret, false));
        }
    }
    else {

        
    }
    return;

}

// start a unix socket server and run indefinitely
int startserv(std::any temp) {
    constexpr const char* socket_path = "/tmp/trader.sock";
    const int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return;
    }

    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    std::snprintf(address.sun_path, sizeof(address.sun_path), "%s", socket_path);
    unlink(socket_path);

    if (bind(server_fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == -1) {
        perror("bind");
        close(server_fd);
        return;
    }
    if (listen(server_fd, 8) == -1) {
        perror("listen");
        close(server_fd);
        unlink(socket_path);
        return;
    }

    while (keep_running) {
        const int client_fd = accept(server_fd, nullptr, nullptr);
        if (client_fd == -1) {
            if (errno == EINTR) continue;
            perror("accept");
            break;
        }

        // Message loop for the connected client; read until it disconnects.
        char buffer[1024];
        ssize_t bytes_read;
        while ((bytes_read = recv(client_fd, buffer, sizeof(buffer), 0)) > 0) {
            // Handle the received message here.
            int cmdbyte=buffer[0];
            // bool response=vtable[cmdbyte](std::string(buffer, bytes_read));

            // write(client_fd, response.c_str(), response.size());

        }
        if (bytes_read == -1) perror("recv");
        close(client_fd);
    }

    close(server_fd);
    unlink(socket_path);
}

int stopserv(std::any temp) {

    keep_running=false;
}

int main(int argc, char** argv) {

    vtable[1]=startcluster;
    vtable[2]=stopserv;
    vtable[3]=startserv;
    vtable[4]=filterstocks;
    vtable[5]=placeord;

    vtable[1]("1");
    vtable[2](std::any{1});
    vtable[3](1);

    initkite();
   
    return 0;
}