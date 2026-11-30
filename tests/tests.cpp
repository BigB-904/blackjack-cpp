// Unit tests for the blackjack rules. Run with: make test
#include <iostream>
#include <map>
#include <random>

#include "Cards.h"

namespace {
int checks = 0, failures = 0;

#define CHECK(condition)                                                                      \
    do {                                                                                      \
        ++checks;                                                                             \
        if (!(condition)) {                                                                   \
            ++failures;                                                                       \
            std::cerr << __FILE__ << ':' << __LINE__ << ": check failed: " #condition << '\n'; \
        }                                                                                     \
    } while (0)

Hand hand(std::initializer_list<int> ranks) {
    Hand h;
    for (int r : ranks) h.add({r, Suit::Spades});
    return h;
}

void countsHandValues() {
    CHECK(hand({10, 7}).value() == 17);
    CHECK(hand({13, 12}).value() == 20);    // face cards are worth 10
    CHECK(hand({1, 13}).value() == 21);     // ace + king
    CHECK(hand({1, 1, 9}).value() == 21);   // 11 + 1 + 9
    CHECK(hand({1, 13, 5}).value() == 16);  // the ace drops to 1 to avoid busting
    CHECK(hand({1, 1, 1, 1}).value() == 14);
    CHECK(hand({10, 6, 9}).value() == 25);
}

void detectsSoftHandsAndBlackjack() {
    CHECK(hand({1, 6}).isSoft());
    CHECK(!hand({1, 6, 10}).isSoft());  // hard 17
    CHECK(!hand({10, 7}).isSoft());
    CHECK(hand({1, 12}).isBlackjack());
    CHECK(!hand({7, 7, 7}).isBlackjack());  // 21, but not a natural
    CHECK(hand({10, 6, 9}).isBust());
}

void shoeHoldsEveryCard() {
    Shoe shoe(6, 1);
    CHECK(shoe.size() == 312u);
    std::map<int, int> perRank;
    for (int i = 0; i < 312; ++i) ++perRank[shoe.draw().rank];
    bool even = perRank.size() == 13;
    for (const auto& entry : perRank)
        if (entry.second != 24) even = false;  // 4 suits x 6 decks
    CHECK(even);
}

void shoeAsksForAShuffleAtTheCutCard() {
    Shoe shoe(1, 1);
    for (int i = 0; i < 38; ++i) shoe.draw();
    CHECK(!shoe.needsShuffle());
    shoe.draw();
    CHECK(shoe.needsShuffle());  // 39 of 52 dealt
    shoe.shuffle();
    CHECK(shoe.remaining() == 52u);
}

void dealerStandsOnAll17s() {
    CHECK(dealerShouldHit(hand({10, 6})));
    CHECK(!dealerShouldHit(hand({10, 7})));
    CHECK(!dealerShouldHit(hand({1, 6})));  // soft 17: stand
    CHECK(dealerShouldHit(hand({1, 5})));
}

void settlesHands() {
    CHECK(settle(hand({1, 13}), hand({10, 9})) == Outcome::Blackjack);
    CHECK(settle(hand({1, 13}), hand({1, 12})) == Outcome::Push);  // both naturals
    CHECK(settle(hand({7, 7, 7}), hand({1, 12})) == Outcome::Loss);  // 21 loses to a natural
    CHECK(settle(hand({10, 8}), hand({10, 7})) == Outcome::Win);
    CHECK(settle(hand({10, 7}), hand({10, 8})) == Outcome::Loss);
    CHECK(settle(hand({10, 7}), hand({10, 7})) == Outcome::Push);
    CHECK(settle(hand({10, 2}), hand({10, 6, 9})) == Outcome::Win);   // dealer busts
    CHECK(settle(hand({10, 6, 9}), hand({10, 6, 9})) == Outcome::Bust);  // player busts first
}

void paysCorrectly() {
    CHECK(payout(Outcome::Blackjack, 20) == 30);  // 3:2
    CHECK(payout(Outcome::Win, 20) == 20);
    CHECK(payout(Outcome::Push, 20) == 0);
    CHECK(payout(Outcome::Loss, 20) == -20);
    CHECK(payout(Outcome::Bust, 20) == -20);
}

void followsBasicStrategy() {
    const Card six{6, Suit::Hearts}, ten{13, Suit::Clubs}, ace{1, Suit::Spades}, four{4, Suit::Clubs}, nine{9, Suit::Hearts},
        two{2, Suit::Clubs};
    CHECK(basicStrategy(hand({10, 6}), ten, true) == Move::Hit);     // hard 16 vs 10
    CHECK(basicStrategy(hand({10, 6}), six, true) == Move::Stand);   // hard 16 vs 6
    CHECK(basicStrategy(hand({10, 2}), four, true) == Move::Stand);  // hard 12 vs 4
    CHECK(basicStrategy(hand({10, 2}), two, true) == Move::Hit);     // hard 12 vs 2
    CHECK(basicStrategy(hand({6, 5}), six, true) == Move::Double);   // 11 vs 6
    CHECK(basicStrategy(hand({6, 5}), ace, true) == Move::Hit);      // 11 vs ace
    CHECK(basicStrategy(hand({6, 5}), six, false) == Move::Hit);     // can't double: hit instead
    CHECK(basicStrategy(hand({1, 7}), nine, true) == Move::Hit);     // soft 18 vs 9
    CHECK(basicStrategy(hand({1, 7}), two, true) == Move::Stand);    // soft 18 vs 2
    CHECK(basicStrategy(hand({1, 7}), six, false) == Move::Stand);   // soft 18 vs 6, no double
    CHECK(basicStrategy(hand({1, 8}), six, true) == Move::Stand);    // soft 19
    CHECK(basicStrategy(hand({10, 8}), ace, true) == Move::Stand);
}

// Simulates many hands played by basic strategy: the house edge should be small
void basicStrategyKeepsTheHouseEdgeSmall() {
    Shoe shoe(6, 2024);
    long long net = 0;
    const int hands = 200000;
    for (int i = 0; i < hands; ++i) {
        if (shoe.needsShuffle()) shoe.shuffle();
        Hand player, dealer;
        player.add(shoe.draw());
        dealer.add(shoe.draw());
        player.add(shoe.draw());
        dealer.add(shoe.draw());
        int bet = 10;
        if (!player.isBlackjack() && !dealer.isBlackjack()) {
            while (player.value() < 21) {
                const Move m = basicStrategy(player, dealer.cards()[0], player.cards().size() == 2);
                if (m == Move::Stand) break;
                player.add(shoe.draw());
                if (m == Move::Double) {
                    bet *= 2;
                    break;
                }
            }
            if (!player.isBust())
                while (dealerShouldHit(dealer)) dealer.add(shoe.draw());
        }
        net += payout(settle(player, dealer), bet);
    }
    const double edge = -static_cast<double>(net) / (hands * 10.0) * 100.0;
    std::cout << "  house edge against basic strategy over " << hands << " hands: " << edge << "%\n";
    CHECK(edge > -1.5 && edge < 2.5);  // without splitting, roughly 0.5-1.5% in the house's favour
}
}  // namespace

int main() {
    countsHandValues();
    detectsSoftHandsAndBlackjack();
    shoeHoldsEveryCard();
    shoeAsksForAShuffleAtTheCutCard();
    dealerStandsOnAll17s();
    settlesHands();
    paysCorrectly();
    followsBasicStrategy();
    basicStrategyKeepsTheHouseEdgeSmall();

    std::cout << (failures == 0 ? "All " : "") << checks - failures << '/' << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
