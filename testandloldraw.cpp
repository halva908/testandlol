#include <iostream>
#include <vector>
#include <string>
#include <pqxx/pqxx>


class ClientManager {
public:
    ClientManager(const std::string& connection_str)
        : c(connection_str) {}

    void initDbStructure() {
        pqxx::work tx{ c };

        tx.exec("DROP TABLE IF EXISTS phones;");
        tx.exec("DROP TABLE IF EXISTS clients;");

        tx.exec(R"(
            CREATE TABLE clients (
                id SERIAL PRIMARY KEY,
                first_name VARCHAR(50) NOT NULL,
                last_name VARCHAR(50) NOT NULL,
                email VARCHAR(100) UNIQUE NOT NULL
            );
        )");

        tx.exec(R"(
            CREATE TABLE phones (
                id SERIAL PRIMARY KEY,
                client_id INTEGER REFERENCES clients(id) ON DELETE CASCADE,
                phone_number VARCHAR(20) NOT NULL
            );
        )");

        tx.commit();
        std::cout << "Structure created successfully.\n";
    }

    int addClient(const std::string& firstName, const std::string& lastName, const std::string& email) {
        pqxx::work tx{ c };
        pqxx::result res = tx.exec(
            "INSERT INTO clients (first_name, last_name, email) VALUES ($1, $2, $3) RETURNING id;",
            pqxx::params{ firstName, lastName, email }
        );
        tx.commit();
        return res[0][0].as<int>();
    }

    void addPhoneNumber(int clientId, const std::string& phoneNumber) {
        pqxx::work tx{ c };
        tx.exec(
            "INSERT INTO phones (client_id, phone_number) VALUES ($1, $2);",
            pqxx::params{ clientId, phoneNumber }
        );
        tx.commit();
    }

    void updateClient(int clientId, const std::string& firstName, const std::string& lastName, const std::string& email) {
        pqxx::work tx{ c };
        tx.exec(
            "UPDATE clients SET first_name = $1, last_name = $2, email = $3 WHERE id = $4;",
            pqxx::params{ firstName, lastName, email, clientId }
        );
        tx.commit();
    }

    void removePhoneNumber(int clientId, const std::string& phoneNumber) {
        pqxx::work tx{ c };
        tx.exec(
            "DELETE FROM phones WHERE client_id = $1 AND phone_number = $2;",
            pqxx::params{ clientId, phoneNumber }
        );
        tx.commit();
    }

    void removeClient(int clientId) {
        pqxx::work tx{ c };
        tx.exec("DELETE FROM clients WHERE id = $1;", pqxx::params{ clientId });
        tx.commit();
    }

    void findClient(const std::string& query) {
        pqxx::work tx{ c };
        std::cout << "\n--- Searching for: " << query << " ---\n";

        pqxx::result res = tx.exec(
            "SELECT DISTINCT c.id, c.first_name, c.last_name, c.email "
            "FROM clients c "
            "LEFT JOIN phones p ON c.id = p.client_id "
            "WHERE c.first_name = $1 OR c.last_name = $1 OR c.email = $1 OR p.phone_number = $1;",
            pqxx::params{ query }
        );

        if (res.empty()) {
            std::cout << "No clients found." << std::endl;
        }

        for (auto const& row : res) {
            std::cout << "Found: ID " << row["id"].as<int>() << " | "
                << row["first_name"].as<std::string>() << " "
                << row["last_name"].as<std::string>() << " | Email: "
                << row["email"].as<std::string>() << "\n";
        }
    }

private:
    pqxx::connection c;
};

int main() {
    system("chcp 65001");

    try {
        std::string conn_str = "host=localhost port=5432 dbname=client_db user=my_user password=my_password";
        ClientManager manager(conn_str);

        manager.initDbStructure();

        int id1 = manager.addClient("Ivan", "Ivanov", "ivan@mail.ru");
        int id2 = manager.addClient("Petr", "Petrov", "petr@yandex.ru");
        std::cout << "Added clients with IDs: " << id1 << ", " << id2 << "\n";

        manager.addPhoneNumber(id1, "+79991112233");
        manager.addPhoneNumber(id1, "+79005554433");
        manager.addPhoneNumber(id2, "+71110000000");
        std::cout << "Phones added.\n";

        manager.updateClient(id1, "Ivan", "Sidorov", "sidorov_new@mail.ru");
        std::cout << "Client updated.\n";

        manager.findClient("petr@yandex.ru");

        manager.findClient("+79005554433");

        manager.removePhoneNumber(id1, "+79991112233");
        std::cout << "Phone removed.\n";

        manager.removeClient(id2);
        std::cout << "Client " << id2 << " removed.\n";

        std::cout << "\nWork finished successfully!\n";

    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}