#include <Geode/Geode.hpp>
#include <Geode/modify/AchievementManager.hpp>
#include <filesystem>
#include <sstream>
#include <string>

using namespace geode::prelude;

$execute {
    for (const auto& path : {
        Mod::get()->getConfigDir(),
        Mod::get()->getSaveDir(),
        Mod::get()->getTempDir()
    }) {
        CCFileUtils::get()->addPriorityPath(path.string().c_str());
    }
}

class $modify(MLE_AchievementManager, AchievementManager) {
    void resortAchievements() {
        // i can't regenerate changed sort at runtime cuz im stupid
        auto createdOrLoadedFileDeleted = false;
        createdOrLoadedFileDeleted = !fileExistsInSearchPaths("achievements-sort.txt")
            && CCFileUtils::get()->m_fullPathCache.contains("achievements-sort.txt");
        if (createdOrLoadedFileDeleted) return game::restart(true);

        // create (and load) or load sort
        if (!fileExistsInSearchPaths("achievements-sort.txt")) {
            std::ostringstream list;
            for (auto dict : CCArrayExt<CCDictionary*>(m_allAchievementsSorted)) {
                list << CCDictionaryExt<std::string, CCString*>(
                    dict
                )["identifier"]->getCString() << "\n";
            }
            file::writeStringSafe(
                Mod::get()->getConfigDir() / "achievements-sort.txt",
                list.str()
            ).isOk();
            resortAchievements();
        } else {
            auto sortPath = CCFileUtils::get()->fullPathForFilename(
                "achievements-sort.txt", 0
            );
            auto list = file::readString(std::filesystem::path(sortPath)).unwrapOr("");
            m_allAchievementsSorted->removeAllObjects();
            for (auto identifier : string::split(list, "\n")) {
                if (identifier.empty()) continue;
                auto dict = getAchievementsWithID(identifier.c_str());
                if (dict) m_allAchievementsSorted->addObject(dict);
            }
        }
    }

    $override void addAchievement(
        std::string identifier, std::string title,
        std::string achievedDescription, std::string unachievedDescription,
        std::string icon, int limits
    ) {
        if (this->getUserObject("is-data-file-generating"_spr)) {
            auto jsonPath = CCFileUtils::get()->fullPathForFilename(
                "achievements.json", 0
            );
            auto val = file::readJson(std::filesystem::path(jsonPath)).unwrapOr(matjson::Value());

            auto entry = matjson::Value();
            entry["title"] = title;
            entry["achievedDescription"] = achievedDescription;
            entry["unachievedDescription"] = unachievedDescription;
            entry["icon"] = icon;
            entry["limits"] = limits;

            val[identifier] = entry;

            file::writeToJson(std::filesystem::path(jsonPath), val).err();
        } else {
            AchievementManager::addAchievement(
                identifier, title,
                achievedDescription, unachievedDescription,
                icon, limits
            );
        }
    }

    $override void addManualAchievements() {
        if (!fileExistsInSearchPaths("achievements.json")) {
            // generate default file
            file::writeStringSafe(Mod::get()->getConfigDir() / "achievements.json", "{}").err();
            auto object = new CCObject();
            object->autorelease();
            setUserObject("is-data-file-generating"_spr, object);
            AchievementManager::addManualAchievements();
            setUserObject("is-data-file-generating"_spr, nullptr);
            addManualAchievements();
        } else {
            auto jsonPath = CCFileUtils::get()->fullPathForFilename(
                "achievements.json", 0
            );
            auto val = file::readJson(std::filesystem::path(jsonPath)).unwrapOr(matjson::Value());
            for (auto& [identifier, entry] : val) {
                AchievementManager::addAchievement(
                    identifier,
                    entry["title"].asString().unwrapOr("err"),
                    entry["achievedDescription"].asString().unwrapOr("err"),
                    entry["unachievedDescription"].asString().unwrapOr("err"),
                    entry["icon"].asString().unwrapOr("err"),
                    entry["limits"].asInt().unwrapOr(0)
                );
            }
        }

        queueInMainThread(
            [aw = Ref(this)] {
                if (aw) aw->resortAchievements();
            }
        );
    }

    inline static auto s_Events = matjson::Value();
};
