#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static const fs::path SAVE_DIR = "saved_characters";
static const std::array<std::string, 6> abilityList = {"STR","DEX","CON","INT","WIS","CHA"};

static std::string trim(std::string s) {
  auto notspace = [](unsigned char c){ return !std::isspace(c); };
  s.erase(s.begin(), std::find_if(s.begin(), s.end(), notspace));
  s.erase(std::find_if(s.rbegin(), s.rend(), notspace).base(), s.end());
  return s;
}

static std::string toLower(std::string s) {
  for (auto &c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

static std::string sanitizeFilename(std::string s) {
  
  for (auto &c : s) {
    if (std::isspace((unsigned char)c)) c = '_';
    else if (!(std::isalnum((unsigned char)c) || c=='_' || c=='-' )) c = '_';
  }
  if (s.empty()) s = "character";
  return s;
}

static int getModifier(int score) {
  return (score - 10) / 2; 
}

static int getModifierFloor(int score) {
  
  int x = score - 10;
  if (x >= 0) return x / 2;
  
  return - ((-x + 1) / 2);
}

static std::string formatMod(int mod) {
  if (mod >= 0) return "+" + std::to_string(mod);
  return std::to_string(mod);
}

static std::optional<int> parseInt(const std::string& s) {
  try {
    size_t idx = 0;
    int v = std::stoi(trim(s), &idx);
    if (idx != trim(s).size()) return std::nullopt;
    return v;
  } catch (...) {
    return std::nullopt;
  }
}

static std::string promptLine(const std::string& q) {
  std::cout << q;
  std::string line;
  std::getline(std::cin, line);
  return trim(line);
}

struct Character {
  std::string name;
  std::string race;
  std::string clazz;
  std::string subclass;
  int level = 1;
  std::map<std::string,int> stats; // STR..CHA
};

struct RNG {
  std::mt19937 rng;
  RNG() : rng((unsigned)std::chrono::high_resolution_clock::now().time_since_epoch().count()) {}
  int d(int sides) {
    std::uniform_int_distribution<int> dist(1, sides);
    return dist(rng);
  }
};

static std::map<std::string, std::map<std::string, std::string>> raceTraits() {
  
  return {
    {"Human", {
      {"speed", "30ft"},
      {"abilities", "Adrenaline Rush, Strength of Humanity"},
      {"bonus", "+2 and +1 to two ability scores (you choose)"}
    }},
    {"Krill", {
      {"speed", "30ft"},
      {"vision", "Darkvision 60ft"},
      {"rest", "Wary Hypnogogia (4hr trance)"},
      {"morph", "Starts as Acolyte"}
    }}
  };
}

struct SubclassInfo {
  std::string description;
  std::vector<std::string> grenades;
  struct Ability { int level; std::string name; std::string desc; };
  std::vector<Ability> abilities;
};

static std::map<std::string, std::map<std::string, SubclassInfo>> classData() {

  return {
    {"Hunter", {
      {"Gunslinger", {
        "Precision shooting and solar light abilities.",
        {"Incendiary","Swarm","Thermite"},
        {
          {1,  "Golden Gun",          "Flaming pistol of solar death."},
          {3,  "Knife Trick",         "Fan of burning knives."},
          {6,  "Explosive Precision", "Kills create solar explosions."},
          {10, "Line 'Em Up",         "Golden Gun enhanced."}
        }
      }}
    }},
    {"Warlock", {
      {"Dawnblade", {
        "Solar light powers of flight and fire.",
        {"Solar","Firebolt","Fusion"},
        {
          {1,  "Daybreak",      "Wings of fire and flaming sword."},
          {3,  "Igniting Touch","Melee ignites enemies."},
          {6,  "Icarus Dash",   "Air dashing powered by light."},
          {10, "Phoenix Dive",  "Healing dive from midair."}
        }
      }}
    }},
    {"Titan", {
      {"Sentinel", {
        "Void shields and defensive tactics.",
        {"Magnetic","Suppressor","Voidwall"},
        {
          {1,  "Sentinel Shield",  "Void shield for defense or offense."},
          {3,  "Shield Throw",     "Ricochet throwing shield."},
          {6,  "Defensive Strike", "Melee buff for allies."},
          {10, "Ward of Dawn",     "Indestructible void dome."}
        }
      }}
    }}
  };
}

static std::vector<int> roll4d6_drop_lowest(RNG& R) {
  std::vector<int> rolls(4);
  for (int i=0;i<4;i++) rolls[i] = R.d(6);
  std::sort(rolls.begin(), rolls.end());
  return rolls;
}

static std::map<std::string,int> rollStatsInteractive(RNG& R) {
  std::map<std::string,int> stats;
  for (const auto& ab : abilityList) {
    auto rolls = roll4d6_drop_lowest(R);
    int dropped = rolls[0];
    int total = rolls[1] + rolls[2] + rolls[3];
    std::cout << "Rolling " << ab << ": ["
              << rolls[0] << ", " << rolls[1] << ", " << rolls[2] << ", " << rolls[3]
              << "] \xE2\x86\x92 drop " << dropped << " \xE2\x86\x92 " << total << "\n";
    stats[ab] = total;
  }
  return stats;
}

static void displayCharacterSheet(const Character& c) {
  std::cout << "\n--- Character Sheet: " << c.name << " (Level " << c.level << ") ---\n";

  auto traits = raceTraits();
  auto itR = traits.find(c.race);
  if (itR != traits.end()) {
    std::cout << "Race: " << c.race << "\n";
    for (const auto& [k,v] : itR->second) {
      std::cout << " " << (k.empty() ? k : (std::string(1,(char)std::toupper((unsigned char)k[0])) + k.substr(1)))
                << ": " << v << "\n";
    }
  } else if (!c.race.empty()) {
    std::cout << "Race: " << c.race << "\n";
  }

  auto classes = classData();
  std::cout << "\nClass: " << c.clazz << " \xE2\x86\x92 " << c.subclass << "\n";
  auto itC = classes.find(c.clazz);
  if (itC != classes.end()) {
    auto itS = itC->second.find(c.subclass);
    if (itS != itC->second.end()) {
      const auto& sub = itS->second;
      if (!sub.description.empty()) std::cout << " " << sub.description << "\n";
      if (!sub.grenades.empty()) {
        std::cout << " Grenades: ";
        for (size_t i=0;i<sub.grenades.size();i++) {
          if (i) std::cout << ", ";
          std::cout << sub.grenades[i];
        }
        std::cout << "\n";
      }
      if (!sub.abilities.empty()) {
        std::cout << "\nUnlocked Abilities:\n";
        for (const auto& a : sub.abilities) {
          if (c.level >= a.level) {
            std::cout << " \xE2\x80\xA2 " << a.name << " (Level " << a.level << "): " << a.desc << "\n";
          }
        }
      }
    }
  }

  std::cout << "\nAbility Scores:\n";
  for (const auto& ab : abilityList) {
    int score = 0;
    auto it = c.stats.find(ab);
    if (it != c.stats.end()) score = it->second;
    int mod = getModifierFloor(score);
    std::cout << " " << ab << ": " << score << " (" << formatMod(mod) << ")\n";
  }

  if (toLower(c.name) == "fizzbuzz") {
    std::cout << "\nThe lord of counting awaits...\n\n";
    for (int i=1;i<=100;i++) {
      if (i % 15 == 0) std::cout << "FizzBuzz\n";
      else if (i % 3 == 0) std::cout << "Fizz\n";
      else if (i % 5 == 0) std::cout << "Buzz\n";
      else std::cout << i << "\n";
    }
  }

  std::cout << "\n";
}

static std::string jsonEscape(const std::string& s) {
  std::ostringstream o;
  for (char c : s) {
    switch (c) {
      case '\\': o << "\\\\"; break;
      case '"':  o << "\\\""; break;
      case '\n': o << "\\n"; break;
      case '\r': o << "\\r"; break;
      case '\t': o << "\\t"; break;
      default:
        if ((unsigned char)c < 0x20) {
          o << "\\u" << std::hex << std::setw(4) << std::setfill('0') << (int)(unsigned char)c << std::dec;
        } else o << c;
    }
  }
  return o.str();
}

static std::string characterToJson(const Character& c) {
  std::ostringstream o;
  o << "{\n";
  o << "  \"name\": \"" << jsonEscape(c.name) << "\",\n";
  o << "  \"race\": \"" << jsonEscape(c.race) << "\",\n";
  o << "  \"class\": \"" << jsonEscape(c.clazz) << "\",\n";
  o << "  \"subclass\": \"" << jsonEscape(c.subclass) << "\",\n";
  o << "  \"level\": " << c.level << ",\n";
  o << "  \"stats\": {\n";
  for (size_t i=0;i<abilityList.size();i++) {
    const auto& ab = abilityList[i];
    int v = 0;
    auto it = c.stats.find(ab);
    if (it != c.stats.end()) v = it->second;
    o << "    \"" << ab << "\": " << v << (i+1<abilityList.size() ? "," : "") << "\n";
  }
  o << "  }\n";
  o << "}\n";
  return o.str();
}

static std::optional<Character> loadCharacterJson(const fs::path& p) {

  std::ifstream in(p);
  if (!in) return std::nullopt;
  std::string s((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

  auto getStringField = [&](const std::string& key)->std::optional<std::string>{
    std::string pat = "\"" + key + "\"";
    auto pos = s.find(pat);
    if (pos == std::string::npos) return std::nullopt;
    pos = s.find(':', pos);
    if (pos == std::string::npos) return std::nullopt;
    pos = s.find('"', pos);
    if (pos == std::string::npos) return std::nullopt;
    auto end = s.find('"', pos+1);
    if (end == std::string::npos) return std::nullopt;
    return s.substr(pos+1, end-(pos+1));
  };

  auto getIntField = [&](const std::string& key)->std::optional<int>{
    std::string pat = "\"" + key + "\"";
    auto pos = s.find(pat);
    if (pos == std::string::npos) return std::nullopt;
    pos = s.find(':', pos);
    if (pos == std::string::npos) return std::nullopt;
    auto end = s.find_first_of(",\n}", pos+1);
    if (end == std::string::npos) end = s.size();
    auto num = trim(s.substr(pos+1, end-(pos+1)));
    return parseInt(num);
  };

  Character c;
  if (auto v = getStringField("name")) c.name = *v;
  if (auto v = getStringField("race")) c.race = *v;
  if (auto v = getStringField("class")) c.clazz = *v;
  if (auto v = getStringField("subclass")) c.subclass = *v;
  if (auto v = getIntField("level")) c.level = *v;

  for (const auto& ab : abilityList) {
    
    std::string pat = "\"" + ab + "\"";
    auto pos = s.find(pat);
    if (pos != std::string::npos) {
      pos = s.find(':', pos);
      if (pos != std::string::npos) {
        auto end = s.find_first_of(",\n}", pos+1);
        if (end == std::string::npos) end = s.size();
        auto num = trim(s.substr(pos+1, end-(pos+1)));
        if (auto iv = parseInt(num)) c.stats[ab] = *iv;
      }
    }
  }
  return c;
}

static void ensureSaveDir() {
  if (!fs::exists(SAVE_DIR)) fs::create_directories(SAVE_DIR);
}

static void saveCharacter(const Character& c, const fs::path& file) {
  std::ofstream out(file);
  out << characterToJson(c);
}

static std::vector<fs::path> listSavedCharacters() {
  ensureSaveDir();
  std::vector<fs::path> files;
  for (const auto& e : fs::directory_iterator(SAVE_DIR)) {
    if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
  }
  std::sort(files.begin(), files.end());
  return files;
}

static Character parseDndFile(const fs::path& file) {
  std::ifstream in(file);
  if (!in) throw std::runtime_error("Could not open file: " + file.string());
  std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

  
  Character c;

  std::vector<std::string> tokens;
  {
    std::istringstream iss(text);
    std::string t;
    while (iss >> t) tokens.push_back(t);
  }

  auto isKey = [](const std::string& t){
    return t=="name:" || t=="race:" || t=="class:" || t=="subclass:";
  };

  for (size_t i=0;i<tokens.size();i++) {
    const auto& t = tokens[i];
    if (t=="name:" && i+1<tokens.size()) {
      std::string v = tokens[++i];
      while (i+1<tokens.size() && !isKey(tokens[i+1])) v += " " + tokens[++i];
      c.name = trim(v);
    } else if (t=="race:" && i+1<tokens.size()) {
      c.race = tokens[++i];
    } else if (t=="class:" && i+1<tokens.size()) {
      c.clazz = tokens[++i];
    } else if (t=="subclass:" && i+1<tokens.size()) {
      c.subclass = tokens[++i];
    }
  }

  return c;
}

static void runInterpreter(const fs::path& file) {
  RNG R;
  Character c = parseDndFile(file);

  
  while (true) {
    auto s = promptLine("Enter level: ");
    auto iv = parseInt(s);
    if (iv && *iv >= 1 && *iv <= 20) { c.level = *iv; break; }
    std::cout << "Please enter a level 1-20.\n";
  }

  c.stats = rollStatsInteractive(R);

  ensureSaveDir();
  auto ts = std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::system_clock::now().time_since_epoch()).count();

  fs::path out = SAVE_DIR / (sanitizeFilename(c.name) + "_" + std::to_string(ts) + ".json");
  saveCharacter(c, out);
  displayCharacterSheet(c);
}

static void runCharacterSearch() {
  RNG R;
  auto files = listSavedCharacters();
  if (files.empty()) { std::cout << "No saved characters found.\n"; return; }

  std::cout << "\nSaved Characters:\n";
  std::vector<Character> meta(files.size());
  for (size_t i=0;i<files.size();i++) {
    auto c = loadCharacterJson(files[i]);
    if (!c) continue;
    meta[i] = *c;
    std::cout << " [" << (i+1) << "] " << meta[i].name << " (Level " << meta[i].level << ")\n";
  }

  auto ch = parseInt(promptLine("\nEnter character number: "));
  if (!ch || *ch < 1 || (size_t)*ch > files.size()) { std::cout << "Invalid selection.\n"; return; }

  fs::path selected = files[(size_t)*ch - 1];
  auto loaded = loadCharacterJson(selected);
  if (!loaded) { std::cout << "Could not load character.\n"; return; }
  Character character = *loaded;

  bool exitMenu = false;
  while (!exitMenu) {
    std::cout << "\n1. View Character\n2. Reroll Stats\n3. Edit Stats\n4. Edit Name\n5. Exit\n";
    auto action = promptLine("Choose an option: ");

    if (action == "1") {
      displayCharacterSheet(character);
    } else if (action == "2") {
      character.stats = rollStatsInteractive(R);
      std::cout << "Stats rerolled.\n";
    } else if (action == "3") {
      for (const auto& ab : abilityList) {
        int cur = character.stats.count(ab) ? character.stats[ab] : 0;
        auto nv = promptLine("Enter new value for " + ab + " (current " + std::to_string(cur) + "): ");
        if (auto iv = parseInt(nv)) character.stats[ab] = *iv;
      }
      std::cout << "Stats updated.\n";
    } else if (action == "4") {
      character.name = promptLine("Enter new character name: ");
      std::cout << "Name updated.\n";
    } else if (action == "5") {
      saveCharacter(character, selected);
      std::cout << "Changes saved. Exiting.\n";
      exitMenu = true;
    } else {
      std::cout << "Invalid choice.\n";
    }
  }
}

static void runCharacterDelete() {
  auto files = listSavedCharacters();
  if (files.empty()) { std::cout << "No saved characters found.\n"; return; }

  std::cout << "\nSaved Characters:\n";
  for (size_t i=0;i<files.size();i++) {
    auto c = loadCharacterJson(files[i]);
    std::string nm = c ? c->name : files[i].filename().string();
    int lvl = c ? c->level : 0;
    std::cout << " [" << (i+1) << "] " << nm << " (Level " << lvl << ")\n";
  }

  auto ch = parseInt(promptLine("\nEnter character number to delete: "));
  if (!ch || *ch < 1 || (size_t)*ch > files.size()) { std::cout << "Invalid selection.\n"; return; }

  auto confirm = toLower(promptLine("Are you sure you want to delete this character? (y/n): "));
  if (confirm == "y") {
    fs::remove(files[(size_t)*ch - 1]);
    std::cout << "Character deleted.\n";
  } else {
    std::cout << "Deletion cancelled.\n";
  }
}

static void runFightForever() {
  RNG R;
  auto files = listSavedCharacters();
  if (files.empty()) { std::cout << "No saved characters to fight.\n"; return; }

  std::uniform_int_distribution<size_t> pick(0, files.size()-1);
  fs::path p = files[pick(R.rng)];

  auto loaded = loadCharacterJson(p);
  if (!loaded) { std::cout << "Could not load a character.\n"; return; }
  Character c = *loaded;

  std::cout << "\nSummoning " << c.name << "...\n";
  int roll = R.d(20);
  std::cout << "Rolled a " << roll << " on a d20!\n";

  auto originalStats = c.stats;

  if (roll == 1) {
    fs::remove(p);
    std::cout << "*** CRITICAL FAILURE ***\n" << c.name << " has been lost to the void.\n";
    return;
  } else if (roll >= 2 && roll <= 10) {
    for (const auto& ab : abilityList) {
      int cur = c.stats.count(ab) ? c.stats[ab] : 0;
      c.stats[ab] = std::max(1, cur - 5);
    }
    std::cout << c.name << " suffers great loss... All stats reduced by 5.\n";
  } else if (roll >= 11 && roll <= 19) {
    for (const auto& ab : abilityList) {
      int cur = c.stats.count(ab) ? c.stats[ab] : 0;
      c.stats[ab] = cur + 5;
    }
    std::cout << c.name << " emerges stronger! All stats increased by 5.\n";
  } else if (roll == 20) {
    if (c.level < 20) {
      c.level++;
      std::cout << c.name << " ascends! Level increased to " << c.level << ".\n";
    } else {
      std::cout << c.name << " is already at the pinnacle (level 20).\n";
    }
  }

  saveCharacter(c, p);

  std::cout << "\nStat Changes:\n";
  std::cout << "ABILITY | BEFORE | AFTER\n";
  std::cout << "------------------------\n";
  for (const auto& ab : abilityList) {
    int before = originalStats.count(ab) ? originalStats[ab] : 0;
    int after  = c.stats.count(ab) ? c.stats[ab] : 0;
    std::cout << std::left << std::setw(6) << ab
              << " | " << std::setw(6) << before
              << " | " << after << "\n";
  }

  displayCharacterSheet(c);
}

int main(int argc, char** argv) {
  if (argc < 2) {
    std::cerr << "Usage:\n"
              << "  d2interpret <file.dnd>\n"
              << "  d2interpret charactersearch\n"
              << "  d2interpret deletecharacter\n"
              << "  d2interpret fightforever\n";
    return 1;
  }

  std::string arg = argv[1];
  try {
    if (arg == "charactersearch") runCharacterSearch();
    else if (arg == "deletecharacter") runCharacterDelete();
    else if (arg == "fightforever") runFightForever();
    else runInterpreter(arg);
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }
  return 0;
}