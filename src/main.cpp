#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Notification.hpp>

using namespace geode::prelude;

namespace {
    // Object IDs (from Geode's ObjectIDs.hpp): 142 = gold coin, 1329 = silver (user) coin.
    constexpr int GOLD_COIN_ID = 142;
    constexpr int SILVER_COIN_ID = 1329;

    bool goldLook() { return Mod::get()->getSettingValue<bool>("gold-visual"); }
    bool goldCount() { return Mod::get()->getSettingValue<bool>("gold-count"); }
    bool goldNotify() { return Mod::get()->getSettingValue<bool>("gold-notify"); }
}

class $modify(SilverToGoldPlayLayer, PlayLayer) {
    struct Fields {
        // A real gold coin object, only used as the source of the gold sprite frame.
        Ref<GameObject> m_goldReference;
    };

    // ---------- 1) Visual: silver coin -> gold coin sprite ----------
    void addObject(GameObject* object) {
        PlayLayer::addObject(object);

        if (object && object->m_objectID == SILVER_COIN_ID && goldLook()) {
            this->makeGold(object);
        }
    }

    void makeGold(GameObject* coin) {
        auto& reference = m_fields->m_goldReference;
        if (!reference) {
            reference = GameObject::createWithKey(GOLD_COIN_ID);
        }
        if (!reference) return;

        if (auto frame = reference->displayFrame()) {
            coin->setDisplayFrame(frame);
        }
    }

    // ---------- 2) Counting: silver coins are added to the gold coin stat ----------
    std::vector<int> collectedSilverCoinIDs() {
        std::vector<int> ids;
        if (!m_collectedItems) return ids;

        CCDictElement* element = nullptr;
        CCDictElement* temp = nullptr;
        HASH_ITER(hh, m_collectedItems->m_pElements, element, temp) {
            auto object = static_cast<GameObject*>(element->getObject());
            if (!object || object->m_objectID != SILVER_COIN_ID) continue;

            // Silver coins are numbered 1..3 inside a level.
            int coinNumber = static_cast<EffectGameObject*>(object)->m_secretCoinID;
            if (coinNumber >= 1 && coinNumber <= 3) {
                ids.push_back(coinNumber);
            }
        }
        return ids;
    }

    bool canAwardGold() {
        if (!m_level || m_isTestMode || m_isPracticeMode) return false;
        if (m_level->m_levelID.value() <= 0) return false;

        // Same rule as silver coins: only online levels.
        auto type = m_level->m_levelType;
        return type == GJLevelType::Saved || type == GJLevelType::SearchResult;
    }

    void levelComplete() {
        // Read the collected coins first, then let the game finish its own logic.
        std::vector<int> coins;
        if (goldCount() && this->canAwardGold()) {
            coins = this->collectedSilverCoinIDs();
        }

        PlayLayer::levelComplete();

        if (coins.empty()) return;

        int added = 0;
        for (int coinNumber : coins) {
            // One gold coin per silver coin per level, never twice (no farming).
            auto key = fmt::format("counted/{}", m_level->getCoinKey(coinNumber));
            if (Mod::get()->getSavedValue<bool>(key, false)) continue;

            Mod::get()->setSavedValue<bool>(key, true);
            added++;
        }

        if (added > 0) {
            // Stat "8" = gold (secret) coins in GameStatsManager.
            GameStatsManager::sharedState()->incrementStat("8", added);
            log::info("Added {} gold coin(s) from silver coins", added);

            if (goldNotify()) {
                Notification::create(
                    fmt::format("+{} Gold Coin{}", added, added == 1 ? "" : "s"),
                    NotificationIcon::Success
                )->show();
            }
        }
    }
};
