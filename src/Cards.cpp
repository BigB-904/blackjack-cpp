#include "Cards.h"

#include <algorithm>

std::string rankLabel(int rank) {
    switch (rank) {
        case 1: return "A";
        case 11: return "J";
        case 12: return "Q";
        case 13: return "K";
        default: return std::to_string(rank);
    }
}

bool isRed(Suit suit) { return suit == Suit::Hearts || suit == Suit::Diamonds; }

Shoe::Shoe(int decks, unsigned seed) : rng_(seed) {
    for (int d = 0; d < decks; ++d)
        for (int s = 0; s < 4; ++s)
            for (int rank = 1; rank <= 13; ++rank) cards_.push_back({rank, static_cast<Suit>(s)});
    shuffle();
}

void Shoe::shuffle() {
    std::shuffle(cards_.begin(), cards_.end(), rng_);
    next_ = 0;
}

Card Shoe::draw() {
    if (next_ >= cards_.size()) shuffle();  // safety net; normally we reshuffle at the cut card
    return cards_[next_++];
}

int Hand::hardTotal() const {
    int total = 0;
    for (const Card& c : cards_) total += c.points();
    return total;
}

bool Hand::hasAce() const {
    return std::any_of(cards_.begin(), cards_.end(), [](const Card& c) { return c.rank == 1; });
}

// Only one ace can ever count as 11 (two would make 22), so it's enough to
// check whether adding 10 to the hard total stays at or under 21.
int Hand::value() const { return isSoft() ? hardTotal() + 10 : hardTotal(); }

bool Hand::isSoft() const { return hasAce() && hardTotal() + 10 <= 21; }

bool dealerShouldHit(const Hand& dealer) { return dealer.value() < 17; }

Outcome settle(const Hand& player, const Hand& dealer) {
    if (player.isBust()) return Outcome::Bust;  // the player loses even if the dealer would bust too
    if (player.isBlackjack() && !dealer.isBlackjack()) return Outcome::Blackjack;
    if (dealer.isBlackjack() && !player.isBlackjack()) return Outcome::Loss;
    if (dealer.isBust()) return Outcome::Win;
    if (player.value() > dealer.value()) return Outcome::Win;
    if (player.value() < dealer.value()) return Outcome::Loss;
    return Outcome::Push;
}

int payout(Outcome outcome, int bet) {
    switch (outcome) {
        case Outcome::Blackjack: return bet * 3 / 2;
        case Outcome::Win: return bet;
        case Outcome::Push: return 0;
        case Outcome::Loss:
        case Outcome::Bust: return -bet;
    }
    return 0;
}

Move basicStrategy(const Hand& hand, Card dealerUpcard, bool canDouble) {
    const int up = dealerUpcard.rank == 1 ? 11 : dealerUpcard.points();
    const int total = hand.value();
    auto doubleOr = [canDouble](Move fallback) { return canDouble ? Move::Double : fallback; };

    if (hand.isSoft()) {
        if (total >= 19) return Move::Stand;
        if (total == 18) {
            if (up >= 3 && up <= 6) return doubleOr(Move::Stand);
            return (up == 2 || up == 7 || up == 8) ? Move::Stand : Move::Hit;
        }
        if (total == 17) return (up >= 3 && up <= 6) ? doubleOr(Move::Hit) : Move::Hit;
        if (total >= 15) return (up >= 4 && up <= 6) ? doubleOr(Move::Hit) : Move::Hit;
        if (total >= 13) return (up == 5 || up == 6) ? doubleOr(Move::Hit) : Move::Hit;
        return Move::Hit;  // soft 12 (two aces)
    }

    if (total >= 17) return Move::Stand;
    if (total >= 13) return up <= 6 ? Move::Stand : Move::Hit;
    if (total == 12) return (up >= 4 && up <= 6) ? Move::Stand : Move::Hit;
    if (total == 11) return up <= 10 ? doubleOr(Move::Hit) : Move::Hit;
    if (total == 10) return up <= 9 ? doubleOr(Move::Hit) : Move::Hit;
    if (total == 9) return (up >= 3 && up <= 6) ? doubleOr(Move::Hit) : Move::Hit;
    return Move::Hit;
}
