// Twenty-One: blackjack in the terminal, with ASCII-art cards, a six-deck shoe,
// doubling down and a basic-strategy hint.
//
//   blackjack            play
//   blackjack --ascii    use S/H/D/C instead of the card suit symbols
//   blackjack --seed 7   play a fixed shuffle
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>

#include "Cards.h"
#include "Terminal.h"

namespace {

constexpr int STARTING_CHIPS = 500;
constexpr int MIN_BET = 10;
constexpr int DECKS = 6;

struct Stats {
    int hands = 0, won = 0, lost = 0, pushed = 0, blackjacks = 0, biggestWin = 0, peakChips = STARTING_CHIPS;
};

struct Table {
    Shoe shoe;
    int chips;
    Stats stats;
    bool ascii;
    bool interactive;
};

std::string suitSymbol(Suit suit, bool ascii) {
    switch (suit) {
        case Suit::Spades: return ascii ? "S" : "\xE2\x99\xA0";  // UTF-8 for the suit symbols
        case Suit::Hearts: return ascii ? "H" : "\xE2\x99\xA5";
        case Suit::Diamonds: return ascii ? "D" : "\xE2\x99\xA6";
        case Suit::Clubs: return ascii ? "C" : "\xE2\x99\xA3";
    }
    return "?";
}

// Draws cards side by side, five text rows high. The dealer's second card can be face down.
std::string renderCards(const std::vector<Card>& cards, bool hideSecond, bool ascii) {
    std::string rows[5];
    for (std::size_t i = 0; i < cards.size(); ++i) {
        rows[0] += "+-----+ ";
        rows[4] += "+-----+ ";
        if (hideSecond && i == 1) {
            for (int r = 1; r <= 3; ++r) rows[r] += std::string("|") + term::BLUE + "/////" + term::RESET + "| ";
            continue;
        }
        const Card& c = cards[i];
        const std::string colour = isRed(c.suit) ? term::RED : "";
        const std::string label = rankLabel(c.rank);
        const std::string pad(5 - label.size(), ' ');
        rows[1] += "|" + colour + label + pad + term::RESET + "| ";
        rows[2] += "|  " + colour + suitSymbol(c.suit, ascii) + term::RESET + "  | ";
        rows[3] += "|" + colour + pad + label + term::RESET + "| ";
    }
    std::string out;
    for (const std::string& row : rows) out += "  " + row + "\n";
    return out;
}

std::string describe(const Hand& hand) {
    std::string text = std::to_string(hand.value());
    if (hand.isBlackjack()) return text + ", blackjack!";
    if (hand.isBust()) return text + ", bust";
    if (hand.isSoft() && hand.value() < 21) text += " soft";
    return text;
}

const char* moveName(Move m) {
    switch (m) {
        case Move::Hit: return "HIT";
        case Move::Stand: return "STAND";
        case Move::Double: return "DOUBLE DOWN";
    }
    return "?";
}

void show(const Table& t, const Hand& player, const Hand& dealer, bool revealDealer, int bet, const std::string& message) {
    if (t.interactive) std::cout << term::CLEAR;
    std::cout << "\n  " << term::BOLD << term::GREEN << "T W E N T Y - O N E" << term::RESET << "    chips " << t.chips
              << "    bet " << bet << term::GRAY << "    shoe " << t.shoe.remaining() << " cards" << term::RESET << "\n\n";
    std::cout << "  Dealer" << (revealDealer ? " (" + describe(dealer) + ")" : "") << '\n'
              << renderCards(dealer.cards(), !revealDealer, t.ascii) << '\n';
    std::cout << "  You (" << describe(player) << ")\n" << renderCards(player.cards(), false, t.ascii) << '\n';
    if (!message.empty()) std::cout << "  " << message << "\n";
}

std::string trimLower(std::string s) {
    s.erase(0, s.find_first_not_of(" \t\r"));
    s.erase(s.find_last_not_of(" \t\r") + 1);
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

void playRound(Table& t, int bet) {
    std::string message;
    if (t.shoe.needsShuffle()) {
        t.shoe.shuffle();
        message = "The dealer shuffles the shoe.";
    }
    Hand player, dealer;
    player.add(t.shoe.draw());
    dealer.add(t.shoe.draw());
    player.add(t.shoe.draw());
    dealer.add(t.shoe.draw());

    // If either side has blackjack, the hand is over immediately
    if (!player.isBlackjack() && !dealer.isBlackjack()) {
        while (player.value() < 21) {
            const bool canDouble = player.cards().size() == 2 && t.chips >= bet * 2;
            show(t, player, dealer, false, bet, message);
            std::cout << "  [h]it   [s]tand" << (canDouble ? "   [d]ouble down" : "") << "   [?] hint  > " << std::flush;
            std::string line;
            if (!std::getline(std::cin, line)) line = "s";  // input ended: stand
            line = trimLower(line);
            const char choice = line.empty() ? '\0' : line[0];
            message.clear();

            if (choice == 'h') {
                player.add(t.shoe.draw());
            } else if (choice == 's') {
                break;
            } else if (choice == 'd' && canDouble) {
                bet *= 2;  // double the bet, take exactly one more card, then stand
                player.add(t.shoe.draw());
                break;
            } else if (choice == '?') {
                message = std::string("Basic strategy says: ") + term::BOLD +
                          moveName(basicStrategy(player, dealer.cards()[0], canDouble)) + term::RESET;
            } else {
                message = canDouble ? "Type h, s, d or ?" : "Type h, s or ?";
            }
        }
        if (!player.isBust())
            while (dealerShouldHit(dealer)) dealer.add(t.shoe.draw());
    }

    const Outcome outcome = settle(player, dealer);
    const int change = payout(outcome, bet);
    t.chips += change;
    ++t.stats.hands;
    t.stats.peakChips = std::max(t.stats.peakChips, t.chips);
    t.stats.biggestWin = std::max(t.stats.biggestWin, change);

    const std::string d = std::to_string(dealer.value()), p = std::to_string(player.value());
    const std::string amount = std::to_string(std::abs(change));
    switch (outcome) {
        case Outcome::Blackjack:
            ++t.stats.won;
            ++t.stats.blackjacks;
            message = std::string(term::BOLD) + term::YELLOW + "BLACKJACK! You win " + amount + " chips." + term::RESET;
            break;
        case Outcome::Win:
            ++t.stats.won;
            message = std::string(term::BOLD) + term::GREEN +
                      (dealer.isBust() ? "Dealer busts with " + d + "! " : "You win, " + p + " to " + d + ". ") + "+" +
                      amount + " chips." + term::RESET;
            break;
        case Outcome::Push:
            ++t.stats.pushed;
            message = "Push at " + p + ". Your bet is returned.";
            break;
        case Outcome::Loss:
            ++t.stats.lost;
            message = std::string(term::RED) + (dealer.isBlackjack() ? "Dealer has blackjack. " : "Dealer wins, " + d + " to " + p + ". ") +
                      "-" + amount + " chips." + term::RESET;
            break;
        case Outcome::Bust:
            ++t.stats.lost;
            message = std::string(term::RED) + "Bust with " + p + ". -" + amount + " chips." + term::RESET;
            break;
    }
    show(t, player, dealer, true, bet, message);
}

}  // namespace

int main(int argc, char* argv[]) {
    bool ascii = false;
    unsigned seed = std::random_device{}();
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--ascii") {
            ascii = true;
        } else if (arg == "--seed" && i + 1 < argc) {
            seed = static_cast<unsigned>(std::strtoul(argv[++i], nullptr, 10));
        } else {
            std::cout << "Usage: blackjack [--ascii] [--seed N]\n";
            return arg == "--help" ? 0 : 1;
        }
    }

    term::Session session(false);
    Table table{Shoe(DECKS, seed), STARTING_CHIPS, Stats{}, ascii, term::stdinIsTerminal()};

    std::cout << "\n  " << term::BOLD << term::GREEN << "T W E N T Y - O N E" << term::RESET << "\n\n"
              << "  Get closer to 21 than the dealer without going over.\n"
              << "  Aces count 1 or 11, face cards 10. Blackjack pays 3:2.\n"
              << "  The dealer draws to 16 and stands on all 17s. " << DECKS << "-deck shoe.\n"
              << "  You start with " << STARTING_CHIPS << " chips. Press ? during a hand for a strategy hint.\n";

    int lastBet = 25;
    while (table.chips >= MIN_BET) {
        const int suggested = std::min(lastBet, table.chips);
        std::cout << "\n  " << table.chips << " chips. Your bet (" << MIN_BET << '-' << table.chips << ", Enter for "
                  << suggested << ", q to cash out): " << std::flush;
        std::string line;
        if (!std::getline(std::cin, line)) break;
        line = trimLower(line);
        if (line == "q" || line == "quit") break;

        int bet = suggested;
        if (!line.empty()) {
            char* end = nullptr;
            const long value = std::strtol(line.c_str(), &end, 10);
            if (*end != '\0' || value < MIN_BET || value > table.chips) {
                std::cout << "  Bets must be a whole number from " << MIN_BET << " to " << table.chips << ".\n";
                continue;
            }
            bet = static_cast<int>(value);
        }
        lastBet = bet;
        playRound(table, bet);
    }

    const Stats& s = table.stats;
    if (table.chips < MIN_BET) std::cout << "\n  You're out of chips. The house wins this time.\n";
    const int net = table.chips - STARTING_CHIPS;
    std::cout << "\n  " << term::BOLD << "Final chips: " << table.chips << term::RESET << " ("
              << (net >= 0 ? term::GREEN : term::RED) << (net >= 0 ? "+" : "") << net << term::RESET << ")\n"
              << "  Hands " << s.hands << "   won " << s.won << "   lost " << s.lost << "   pushed " << s.pushed
              << "   blackjacks " << s.blackjacks << "\n  Biggest win " << s.biggestWin << "   peak chips " << s.peakChips
              << "\n\n";
    return 0;
}
