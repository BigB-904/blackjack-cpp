#pragma once

#include <random>
#include <string>
#include <vector>

enum class Suit { Spades, Hearts, Diamonds, Clubs };

struct Card {
    int rank;  // 1 = Ace, 2-10, 11 = Jack, 12 = Queen, 13 = King
    Suit suit;
    int points() const { return rank > 10 ? 10 : rank; }  // an ace is 1 here; Hand decides when it counts as 11
};

std::string rankLabel(int rank);
bool isRed(Suit suit);

// Several decks shuffled together, as in a casino. A "cut card" three
// quarters of the way through signals that it's time to reshuffle.
class Shoe {
public:
    Shoe(int decks, unsigned seed);
    Card draw();
    void shuffle();
    bool needsShuffle() const { return next_ >= cards_.size() * 3 / 4; }
    std::size_t size() const { return cards_.size(); }
    std::size_t remaining() const { return cards_.size() - next_; }

private:
    std::vector<Card> cards_;
    std::size_t next_ = 0;
    std::mt19937 rng_;
};

class Hand {
public:
    void add(Card card) { cards_.push_back(card); }
    int value() const;   // best total: an ace counts as 11 whenever that doesn't bust the hand
    bool isSoft() const;  // an ace is currently being counted as 11
    bool isBlackjack() const { return cards_.size() == 2 && value() == 21; }
    bool isBust() const { return value() > 21; }
    const std::vector<Card>& cards() const { return cards_; }

private:
    int hardTotal() const;
    bool hasAce() const;
    std::vector<Card> cards_;
};

enum class Move { Hit, Stand, Double };
enum class Outcome { Blackjack, Win, Push, Loss, Bust };

bool dealerShouldHit(const Hand& dealer);  // the dealer draws to 16 and stands on every 17
Outcome settle(const Hand& player, const Hand& dealer);
int payout(Outcome outcome, int bet);  // net chips won (positive) or lost (negative); blackjack pays 3:2

// Simplified basic strategy for a multi-deck game where the dealer stands on
// soft 17 (no splitting or surrender). Returns the mathematically best move.
Move basicStrategy(const Hand& player, Card dealerUpcard, bool canDouble);
