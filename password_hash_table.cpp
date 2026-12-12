#include <cstdint>
#include <iomanip>
#include <iostream>
#include <list>
#include <string>
#include <utility>
#include <vector>

uint64_t demoHash(const std::string& s) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) {
        h = (h ^ c) * 1099511628211ULL;
    }
    return h;
}

enum class CollisionStrategy {
    Chaining,
    LinearProbing,
    QuadraticProbing,
    DoubleHashing
};

struct UserRecord {
    std::string username;
    std::string salt;
    uint64_t passwordHash = 0;
};

class HashTable {
private:
    enum class SlotState {
        Empty,
        Occupied,
        Deleted
    };

    struct Slot {
        UserRecord record;
        SlotState state = SlotState::Empty;
    };

    static constexpr std::size_t npos = static_cast<std::size_t>(-1);

    CollisionStrategy strategy;
    std::size_t count = 0;
    std::vector<std::list<UserRecord>> chains;
    std::vector<Slot> slots;

public:
    explicit HashTable(CollisionStrategy strategy, std::size_t capacity = 7)
        : strategy(strategy) {
        capacity = nextPrime(capacity < 3 ? 3 : capacity);

        if (strategy == CollisionStrategy::Chaining) {
            chains.resize(capacity);
        } else {
            slots.resize(capacity);
        }
    }

    bool insert(const UserRecord& record) {
        if (find(record.username) != nullptr) {
            return false;
        }

        if (static_cast<double>(count + 1) / capacity() > maxLoadFactor()) {
            rehash(nextPrime(capacity() * 2 + 1));
        }

        if (insertWithoutResize(record)) {
            return true;
        }

        rehash(nextPrime(capacity() * 2 + 1));
        return insertWithoutResize(record);
    }

    const UserRecord* find(const std::string& username) const {
        if (strategy == CollisionStrategy::Chaining) {
            const auto& bucket = chains[demoHash(username) % chains.size()];

            for (const UserRecord& record : bucket) {
                if (record.username == username) {
                    return &record;
                }
            }

            return nullptr;
        }

        std::size_t index = findSlot(username);
        if (index == npos) {
            return nullptr;
        }

        return &slots[index].record;
    }

    bool remove(const std::string& username) {
        if (strategy == CollisionStrategy::Chaining) {
            auto& bucket = chains[demoHash(username) % chains.size()];

            for (auto iterator = bucket.begin(); iterator != bucket.end(); ++iterator) {
                if (iterator->username == username) {
                    bucket.erase(iterator);
                    --count;
                    return true;
                }
            }

            return false;
        }

        std::size_t index = findSlot(username);
        if (index == npos) {
            return false;
        }

        slots[index].state = SlotState::Deleted;
        --count;
        return true;
    }

    double loadFactor() const {
        return static_cast<double>(count) / capacity();
    }

    std::size_t size() const {
        return count;
    }

    std::size_t capacity() const {
        if (strategy == CollisionStrategy::Chaining) {
            return chains.size();
        }

        return slots.size();
    }

private:
    double maxLoadFactor() const {
        if (strategy == CollisionStrategy::QuadraticProbing) {
            return 0.45;
        }

        return 0.70;
    }

    std::size_t probeIndex(const std::string& username, std::size_t attempt) const {
        std::size_t tableCapacity = capacity();
        std::size_t primary = demoHash(username) % tableCapacity;

        if (strategy == CollisionStrategy::LinearProbing) {
            return (primary + attempt) % tableCapacity;
        }

        if (strategy == CollisionStrategy::QuadraticProbing) {
            return (primary + attempt * attempt) % tableCapacity;
        }

        std::size_t step = 1 + demoHash(username + "#step") % (tableCapacity - 1);
        return (primary + attempt * step) % tableCapacity;
    }

    std::size_t findSlot(const std::string& username) const {
        for (std::size_t attempt = 0; attempt < capacity(); ++attempt) {
            std::size_t index = probeIndex(username, attempt);

            if (slots[index].state == SlotState::Empty) {
                return npos;
            }

            if (slots[index].state == SlotState::Occupied &&
                slots[index].record.username == username) {
                return index;
            }
        }

        return npos;
    }

    bool insertWithoutResize(const UserRecord& record) {
        if (strategy == CollisionStrategy::Chaining) {
            chains[demoHash(record.username) % chains.size()].push_back(record);
            ++count;
            return true;
        }

        std::size_t firstDeleted = npos;

        for (std::size_t attempt = 0; attempt < capacity(); ++attempt) {
            std::size_t index = probeIndex(record.username, attempt);

            if (slots[index].state == SlotState::Occupied) {
                if (slots[index].record.username == record.username) {
                    return false;
                }
                continue;
            }

            if (slots[index].state == SlotState::Deleted) {
                if (firstDeleted == npos) {
                    firstDeleted = index;
                }
                continue;
            }

            if (firstDeleted != npos) {
                index = firstDeleted;
            }

            slots[index].record = record;
            slots[index].state = SlotState::Occupied;
            ++count;
            return true;
        }

        if (firstDeleted != npos) {
            slots[firstDeleted].record = record;
            slots[firstDeleted].state = SlotState::Occupied;
            ++count;
            return true;
        }

        return false;
    }

    void rehash(std::size_t newCapacity) {
        std::vector<UserRecord> records;

        if (strategy == CollisionStrategy::Chaining) {
            for (const auto& bucket : chains) {
                for (const UserRecord& record : bucket) {
                    records.push_back(record);
                }
            }

            chains.assign(newCapacity, {});
        } else {
            for (const Slot& slot : slots) {
                if (slot.state == SlotState::Occupied) {
                    records.push_back(slot.record);
                }
            }

            slots.assign(newCapacity, {});
        }

        count = 0;

        for (const UserRecord& record : records) {
            insertWithoutResize(record);
        }
    }

    static bool isPrime(std::size_t value) {
        if (value < 2) {
            return false;
        }

        for (std::size_t divisor = 2; divisor * divisor <= value; ++divisor) {
            if (value % divisor == 0) {
                return false;
            }
        }

        return true;
    }

    static std::size_t nextPrime(std::size_t value) {
        while (!isPrime(value)) {
            ++value;
        }

        return value;
    }
};

std::string strategyName(CollisionStrategy strategy) {
    switch (strategy) {
        case CollisionStrategy::Chaining:
            return "Separate chaining";
        case CollisionStrategy::LinearProbing:
            return "Linear probing";
        case CollisionStrategy::QuadraticProbing:
            return "Quadratic probing";
        case CollisionStrategy::DoubleHashing:
            return "Double hashing";
    }

    return "Unknown";
}

constexpr char PEPPER[] = "classroom_pepper";

UserRecord makeUser(const std::string& username,
                    const std::string& password,
                    const std::string& salt) {
    return {username, salt, demoHash(salt + password + PEPPER)};
}

bool verifyPassword(const UserRecord& record, const std::string& password) {
    return demoHash(record.salt + password + PEPPER) == record.passwordHash;
}

void verifyStrategies(const std::vector<UserRecord>& users) {
    const std::vector<CollisionStrategy> strategies{
        CollisionStrategy::Chaining,
        CollisionStrategy::LinearProbing,
        CollisionStrategy::QuadraticProbing,
        CollisionStrategy::DoubleHashing
    };

    std::cout << "Collision strategy verification\n";

    for (CollisionStrategy strategy : strategies) {
        HashTable table(strategy, 11);
        bool successful = true;

        for (const UserRecord& user : users) {
            successful = table.insert(user) && successful;
        }

        for (const UserRecord& user : users) {
            successful = table.find(user.username) != nullptr && successful;
        }

        successful = table.remove(users.front().username) && successful;
        successful = table.find(users.front().username) == nullptr && successful;
        successful = table.insert(users.front()) && successful;

        std::cout << "  " << std::left << std::setw(22) << strategyName(strategy)
                  << (successful ? "verified" : "failed")
                  << ", size = " << table.size()
                  << ", load factor = " << std::fixed << std::setprecision(3)
                  << table.loadFactor() << '\n';
    }
}

void attemptLogin(const HashTable& table,
                  const std::string& username,
                  const std::string& password) {
    const UserRecord* user = table.find(username);

    std::cout << "  Login for " << username << ": ";

    if (user == nullptr) {
        std::cout << "unknown user\n";
    } else if (verifyPassword(*user, password)) {
        std::cout << "successful login\n";
    } else {
        std::cout << "failed password\n";
    }
}

int main() {
    const std::vector<UserRecord> users{
        makeUser("alice", "maple42", "salt_alice"),
        makeUser("bob", "river77", "salt_bob"),
        makeUser("carol", "orange19", "salt_carol"),
        makeUser("dave", "tiger88", "salt_dave"),
        makeUser("erin", "violet63", "salt_erin")
    };

    verifyStrategies(users);

    std::cout << "\nAuthentication table\n";
    std::cout << "  Chosen strategy: Separate chaining\n";

    HashTable table(CollisionStrategy::Chaining, 7);

    for (std::size_t i = 0; i < users.size() - 1; ++i) {
        table.insert(users[i]);
    }

    std::size_t capacityBefore = table.capacity();
    double loadBefore = table.loadFactor();
    table.insert(users.back());
    std::size_t capacityAfter = table.capacity();

    std::cout << "  Before fifth user: size = " << users.size() - 1
              << ", capacity = " << capacityBefore
              << ", load factor = " << std::fixed << std::setprecision(3)
              << loadBefore << '\n';
    std::cout << "  After fifth user: size = " << table.size()
              << ", capacity = " << capacityAfter
              << ", load factor = " << table.loadFactor() << '\n';

    if (capacityAfter > capacityBefore) {
        std::cout << "  Rehash event: table resized and all records were reinserted.\n";
    }

    std::cout << "\nLogin demonstrations\n";
    attemptLogin(table, "alice", "maple42");
    attemptLogin(table, "alice", "wrong_password");
    attemptLogin(table, "unknown_user", "maple42");

    std::cout << "\nRemoval demonstration\n";
    bool removed = table.remove("dave");
    std::cout << "  Remove dave: " << (removed ? "removed" : "not found") << '\n';
    attemptLogin(table, "dave", "tiger88");
}
