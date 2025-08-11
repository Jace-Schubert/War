#include <coroutine>
#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <random>
#include <deque>

struct PlayerTask;

// Coroutine Promise
struct PlayerPromise {
    std::string name;
    std::deque<int> deck;
    std::deque<int> discard;
    int peeks_left = 0;

    PlayerTask get_return_object();
    std::suspend_always initial_suspend() { return {}; }
    std::suspend_always final_suspend() noexcept { return {}; }
    void return_void() {}
    void unhandled_exception() { std::terminate(); }
};

// Coroutine Return Object
struct PlayerTask {
    using promise_type = PlayerPromise;
    std::coroutine_handle<PlayerPromise> handle;

    PlayerTask(std::coroutine_handle<PlayerPromise> h) : handle(h) {}
    PlayerTask(PlayerTask&& other) noexcept : handle(other.handle) { other.handle = nullptr; }
    PlayerTask& operator=(PlayerTask&& other) noexcept {
        if (this != &other) {
            if (handle) handle.destroy();
            handle = other.handle;
            other.handle = nullptr;
        }
        return *this;
    }
    ~PlayerTask() {
        if (handle) handle.destroy();
    }

    bool done() const { return !handle || handle.done(); }
    std::string name() const { return handle.promise().name; }
    std::deque<int>& deck() { return handle.promise().deck; }
    std::deque<int>& discard() { return handle.promise().discard; }
    int& peeks_left() { return handle.promise().peeks_left; }
};

PlayerTask PlayerPromise::get_return_object() {
    return PlayerTask{ std::coroutine_handle<PlayerPromise>::from_promise(*this) };
}

// Card Helper 
static std::string card_to_string(int value) {
    switch (value) {
    case 11: return "Jack";
    case 12: return "Queen";
    case 13: return "King";
    case 14: return "Ace";
    default: return std::to_string(value);
    }
}

// Human Player Coroutine
PlayerTask human_player() {
    co_await std::suspend_always{};
}

// AI Player Coroutine
PlayerTask ai_player() {
    co_await std::suspend_always{};
}

// Deck Management
void recycle_if_needed(PlayerTask& player, std::mt19937& rng) {
    if (player.deck().empty() && !player.discard().empty()) {
        std::shuffle(player.discard().begin(), player.discard().end(), rng);
        player.deck() = std::move(player.discard());
        player.discard().clear();
        std::cout << player.name() << " shuffles their discard pile into a new deck.\n";
    }
}

// Draw Card 
bool draw_card(PlayerTask& player, int& out_card, std::mt19937& rng) {
    recycle_if_needed(player, rng);
    if (player.deck().empty()) return false;
    out_card = player.deck().front();
    player.deck().pop_front();
    return true;
}

// Human Draw with Peek/Discard 
bool human_draw(PlayerTask& player, int& out_card, std::mt19937& rng) {
    recycle_if_needed(player, rng);
    if (player.deck().empty()) return false;

    bool discarded_this_turn = false;

    while (!player.deck().empty()) {
        int topCard = player.deck().front();

        std::cout << "\nYour top card is hidden.\n";
        if (player.peeks_left() > 0) {
            std::cout << "Peeks left: " << player.peeks_left() << "\npeek (k), play (p), discard (d)? ";
        }
        else {
            std::cout << "Peek unavailable\nplay (p) or discard (d)? ";
        }

        char choice;
        std::cin >> choice;

        if ((choice == 'k' || choice == 'K') && player.peeks_left() > 0) {
            std::cout << "You peek and see: " << card_to_string(topCard) << "\n";
            player.peeks_left()--;
            continue;
        }

        if (choice == 'd' || choice == 'D') {
            if (!discarded_this_turn) {
                player.discard().push_back(topCard);
                player.deck().pop_front();
                discarded_this_turn = true;
                recycle_if_needed(player, rng);
                if (player.deck().empty()) {
                    std::cout << "No cards left to play!\n";
                    return false;
                }
                continue;
            }
            else {
                std::cout << "You already discarded once this turn — you must play.\n";
            }
        }

        if (choice == 'p' || choice == 'P' || discarded_this_turn) {
            out_card = topCard;
            player.deck().pop_front();
            return true;
        }
    }

    return false;
}

// War Resolution
bool resolve_war(PlayerTask& p1, PlayerTask& p2, std::deque<int>& pile, std::mt19937& rng) {
    std::cout << "WAR! Both players place a card face-down and one face-up...\n";

    for (auto& player : { &p1, &p2 }) {
        int dummy;
        if (!draw_card(*player, dummy, rng)) return false; // no card to place face-down
        pile.push_back(dummy);
    }

    int c1, c2;
    if (!draw_card(p1, c1, rng) || !draw_card(p2, c2, rng)) return false;

    std::cout << p1.name() << " plays " << card_to_string(c1) << " in war.\n";
    std::cout << p2.name() << " plays " << card_to_string(c2) << " in war.\n";

    pile.push_back(c1);
    pile.push_back(c2);

    if (c1 > c2) {
        std::cout << p1.name() << " wins the war and takes " << pile.size() << " cards.\n";
        for (int card : pile) p1.discard().push_back(card);
        pile.clear();
        return true;
    }
    else if (c2 > c1) {
        std::cout << p2.name() << " wins the war and takes " << pile.size() << " cards.\n";
        for (int card : pile) p2.discard().push_back(card);
        pile.clear();
        return true;
    }
    else {
        // War again if tied
        return resolve_war(p1, p2, pile, rng);
    }
}

// Game Loop 
int main() {
    std::mt19937 rng(std::random_device{}());

    // Create a 52-card deck
    std::vector<int> full_deck;
    for (int rank = 2; rank <= 14; ++rank) {
        for (int suit = 0; suit < 4; ++suit) {
            full_deck.push_back(rank);
        }
    }

    std::shuffle(full_deck.begin(), full_deck.end(), rng);

    std::deque<int> d1(full_deck.begin(), full_deck.begin() + 26);
    std::deque<int> d2(full_deck.begin() + 26, full_deck.end());

    auto p1 = human_player();
    p1.handle.promise().name = "Alice";
    p1.handle.promise().deck = std::move(d1);
    p1.handle.promise().peeks_left = 3;

    auto p2 = ai_player();
    p2.handle.promise().name = "Bob";
    p2.handle.promise().deck = std::move(d2);

    int round = 1;
    while (!p1.deck().empty() || !p1.discard().empty()) {
        if ((p1.deck().empty() && p1.discard().empty()) ||
            (p2.deck().empty() && p2.discard().empty())) {
            break;
        }

        std::cout << "\n=== Round " << round << " ===\n";
        std::cout << p1.name() << " has " << (p1.deck().size() + p1.discard().size()) << " cards total.\n";
        std::cout << p2.name() << " has " << (p2.deck().size() + p2.discard().size()) << " cards total.\n";

        int card1, card2;
        if (!human_draw(p1, card1, rng)) { std::cout << p1.name() << " is out of cards!\n"; break; }
        if (!draw_card(p2, card2, rng)) { std::cout << p2.name() << " is out of cards!\n"; break; }

        std::cout << p1.name() << " plays " << card_to_string(card1) << "\n";
        std::cout << p2.name() << " plays " << card_to_string(card2) << "\n";

        std::deque<int> pile = { card1, card2 };

        if (card1 > card2) {
            std::cout << p1.name() << " wins the round.\n";
            for (int card : pile) p1.discard().push_back(card);
        }
        else if (card2 > card1) {
            std::cout << p2.name() << " wins the round.\n";
            for (int card : pile) p2.discard().push_back(card);
        }
        else {
            if (!resolve_war(p1, p2, pile, rng)) break;
        }

        round++;
    }

    // Determine Winner
    if ((p1.deck().empty() && p1.discard().empty()) &&
        (p2.deck().empty() && p2.discard().empty())) {
        std::cout << "\nIt's a draw — both ran out of cards.\n";
    }
    else if (p1.deck().empty() && p1.discard().empty()) {
        std::cout << "\n" << p2.name() << " wins the game!\n";
    }
    else if (p2.deck().empty() && p2.discard().empty()) {
        std::cout << "\n" << p1.name() << " wins the game!\n";
    }
}
