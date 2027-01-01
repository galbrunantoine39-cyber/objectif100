// Objectif 100 : l'entraînement façon Blitzkrieg. Chaque start pos donne un run
// à faire, et les runs s'enchaînent par étapes jusqu'à 0-100.

#include <Geode/Geode.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "Plan.hpp"

using namespace geode::prelude;

// Les trois façons dont un pourcentage peut être compté.
enum class PercentMode { Ticks, Time, Distance };

class $modify(ObjPlayLayer, PlayLayer) {
    struct Fields {
        std::vector<Ref<StartPosObject>> m_starts; // la start pos des bornes 1, 2, ...
        std::vector<float> m_bounds;               // 0, les start pos, 100
        std::vector<std::string> m_boundKeys;      // nom de chaque borne à la sauvegarde
        std::vector<obj100::Run> m_runs;
        std::vector<obj100::Record> m_records;     // un par run
        std::string m_saveKey;
        CCLabelBMFont* m_label = nullptr;
        PercentMode m_mode = PercentMode::Distance;
        float m_from = -1.f;    // départ de l'essai en cours, -1 = aucun
        bool m_cheated = false; // « Ignore Damage » a servi pendant l'essai
        int m_switchTo = -1;    // borne où aller dès que le jeu tourne, -1 = aucune
        bool m_goNext = false;  // aller au run suivant au prochain redémarrage
    };

    // ----- Pourcentages -----

    // Le temps qu'il faut pour arriver à la start pos, vitesses comprises.
    float objTimeTo(StartPosObject* startPos) {
        auto settings = startPos->m_startSettings;
        return this->timeForPos(
            startPos->getPosition(),
            settings ? settings->m_targetOrder : 0,
            settings ? settings->m_targetChannel : 0,
            false, 0
        );
    }

    float objPercent(StartPosObject* startPos, PercentMode mode) {
        float percent = 0.f;
        if (mode == PercentMode::Ticks && m_level->m_timestamp > 0) {
            // La durée du niveau est enregistrée en 240es de seconde.
            percent = this->objTimeTo(startPos) * 240.f / m_level->m_timestamp * 100.f;
        }
        else if (mode == PercentMode::Time) {
            float total = this->timeForPos({ m_levelLength, 0.f }, 0, 0, false, 0);
            if (total > 0.f) percent = this->objTimeTo(startPos) / total * 100.f;
        }
        else if (m_levelLength > 0.f) {
            percent = startPos->getPositionX() / m_levelLength * 100.f;
        }
        return std::clamp(percent, 0.f, 100.f);
    }

    // Le jeu a le dernier mot : à l'apparition sur une start pos, on compare avec
    // le pourcentage qu'il donne et on s'aligne dessus.
    void objAlign() {
        auto fields = m_fields.self();
        if (!m_startPosObject) return;
        if (m_isPracticeMode && m_checkpointArray && m_checkpointArray->count() > 0) return;

        float shown = this->getCurrentPercent();
        if (shown <= 0.f || shown >= 100.f) return;

        for (std::size_t i = 0; i < fields->m_starts.size(); ++i) {
            if (fields->m_starts[i].data() != m_startPosObject) continue;
            if (std::abs(fields->m_bounds[i + 1] - shown) < 0.05f) return;

            // Un écart : le jeu compte peut-être autrement (par exemple avec un mod
            // qui affiche les pourcentages 2.1). On reprend alors sa façon partout.
            for (auto mode : { PercentMode::Ticks, PercentMode::Time, PercentMode::Distance }) {
                if (std::abs(this->objPercent(m_startPosObject, mode) - shown) > 0.5f) continue;
                if (mode != fields->m_mode) {
                    fields->m_mode = mode;
                    for (std::size_t j = 0; j < fields->m_starts.size(); ++j) {
                        fields->m_bounds[j + 1] = this->objPercent(fields->m_starts[j].data(), mode);
                    }
                }
                break;
            }
            fields->m_bounds[i + 1] = shown;
            return;
        }
    }

    // ----- Sauvegarde -----

    // Une start pos est retenue par sa place dans le niveau, pas par son
    // pourcentage : la progression ne bouge pas si le calcul change.
    std::string objBoundKey(StartPosObject* startPos) {
        auto settings = startPos->m_startSettings;
        return fmt::format(
            "{}:{}:{}", std::lround(startPos->getPositionX()),
            settings ? settings->m_targetOrder : 0,
            settings ? settings->m_targetChannel : 0
        );
    }

    std::string objRunKey(std::size_t index) {
        auto fields = m_fields.self();
        auto const& run = fields->m_runs[index];
        return fields->m_boundKeys[run.first] + ">" + fields->m_boundKeys[run.last];
    }

    void objLoad() {
        auto fields = m_fields.self();
        auto const saved = Mod::get()->getSavedValue<matjson::Value>(fields->m_saveKey);
        fields->m_records.assign(fields->m_runs.size(), {});
        for (std::size_t i = 0; i < fields->m_runs.size(); ++i) {
            auto const& entry = saved[this->objRunKey(i)];
            auto& record = fields->m_records[i];
            record.done = entry["done"].asBool().unwrapOr(false);
            record.tries = static_cast<int>(entry["tries"].asInt().unwrapOr(0));
            record.bestFrom = static_cast<float>(entry["from"].asDouble().unwrapOr(0.0));
            record.bestTo = static_cast<float>(entry["to"].asDouble().unwrapOr(0.0));
        }
    }

    void objSave() {
        auto fields = m_fields.self();
        // On part de l'ancienne sauvegarde pour ne rien jeter.
        auto data = Mod::get()->getSavedValue<matjson::Value>(fields->m_saveKey);
        for (std::size_t i = 0; i < fields->m_runs.size(); ++i) {
            auto const& record = fields->m_records[i];
            if (!record.done && record.tries == 0) {
                data.erase(this->objRunKey(i));
                continue;
            }
            auto entry = matjson::Value::object();
            entry.set("done", record.done);
            entry.set("tries", record.tries);
            entry.set("from", record.bestFrom);
            entry.set("to", record.bestTo);
            data.set(this->objRunKey(i), entry);
        }
        Mod::get()->setSavedValue(fields->m_saveKey, data);
    }

    // ----- Ce que la fenêtre et le texte en jeu demandent -----

    bool objActive() {
        return !m_fields->m_runs.empty();
    }

    int objStageCount() {
        return static_cast<int>(m_fields->m_bounds.size()) - 1;
    }

    int objOpenStage() {
        return obj100::openStage(m_fields->m_runs, m_fields->m_records);
    }

    std::vector<int> objRunsOfStage(int stage) {
        std::vector<int> result;
        for (int i = 0; i < static_cast<int>(m_fields->m_runs.size()); ++i) {
            if (m_fields->m_runs[i].stage == stage) result.push_back(i);
        }
        return result;
    }

    obj100::Record objRecord(int index) {
        return m_fields->m_records[index];
    }

    std::string objRunText(int index) {
        return obj100::runText(m_fields->m_bounds, m_fields->m_runs[index]);
    }

    int objRunStart(int index) {
        return m_fields->m_runs[index].first;
    }

    // La borne où le joueur apparaît : 0 = début du niveau, -1 = start pos écartée.
    int objSpawnBound() {
        if (!m_startPosObject) return 0;
        auto fields = m_fields.self();
        for (std::size_t i = 0; i < fields->m_starts.size(); ++i) {
            if (fields->m_starts[i].data() == m_startPosObject) return static_cast<int>(i) + 1;
        }
        return -1;
    }

    // Le texte en bas à gauche : le run de la start pos où on est.
    std::string objStatusText() {
        auto fields = m_fields.self();
        int stage = this->objOpenStage();
        if (stage == 0) return "Tous les runs sont reussis !";

        int spawn = this->objSpawnBound();
        int done = 0;
        int total = 0;
        for (int index : this->objRunsOfStage(stage)) {
            bool passed = fields->m_records[index].done;
            if (fields->m_runs[index].first == spawn) {
                return fmt::format(
                    "Etape {}/{} : {}{}", stage, this->objStageCount(),
                    this->objRunText(index), passed ? " (reussi)" : ""
                );
            }
            total++;
            if (passed) done++;
        }
        return fmt::format(
            "Etape {}/{} : {}/{} runs reussis", stage, this->objStageCount(), done, total
        );
    }

    void objRefresh() {
        auto fields = m_fields.self();
        if (fields->m_label) fields->m_label->setString(this->objStatusText().c_str());
    }

    void objToggle(int index) {
        auto fields = m_fields.self();
        fields->m_records[index].done = !fields->m_records[index].done;
        this->objSave();
        this->objRefresh();
    }

    void objReset() {
        for (auto& record : m_fields->m_records) record = {};
        this->objSave();
        this->objRefresh();
    }

    // ----- Essais -----
    // Comme Blitzkrieg : un essai compte quand on meurt ou quand on finit le
    // niveau. Un essai relancé ou quitté à la main n'est pas gardé.

    void objStartAttempt() {
        auto fields = m_fields.self();
        this->objAlign();
        fields->m_from = this->getCurrentPercent();
        fields->m_cheated = m_ignoreDamage;
        this->objRefresh();
    }

    void objEndAttempt(float reached) {
        auto fields = m_fields.self();
        float from = fields->m_from;
        fields->m_from = -1.f;
        if (from < 0.f || fields->m_cheated || m_ignoreDamage) return;
        if (m_isPracticeMode && Mod::get()->getSettingValue<bool>("ignore-practice")) return;

        auto outcome = obj100::applyAttempt(
            fields->m_bounds, fields->m_runs, fields->m_records, from, reached
        );
        if (outcome.run < 0) return;
        this->objSave();
        this->objRefresh();
        if (outcome.passed) this->objAnnounce(outcome);
    }

    void objAnnounce(obj100::Outcome const& outcome) {
        Notification::create(
            "Run reussi : " + this->objRunText(outcome.run), NotificationIcon::Success
        )->show();

        char const* sound = "highscoreGet02.ogg";
        if (outcome.stageDone > 0) {
            std::string message = this->objOpenStage() == 0
                ? std::string("Bravo, tous les runs sont reussis !")
                : fmt::format("Etape {} terminee !", outcome.stageDone);
            Notification::create(message, NotificationIcon::Success, 2.5f)->show();
            sound = "reward01.ogg";
        }
        FMODAudioEngine::sharedEngine()->playEffect(sound);

        if (Mod::get()->getSettingValue<bool>("auto-next")) m_fields->m_goNext = true;
    }

    // ----- Changer de start pos -----

    // Borne de départ du premier run à faire, -1 si tout est réussi.
    int objNextBound() {
        auto fields = m_fields.self();
        for (std::size_t i = 0; i < fields->m_runs.size(); ++i) {
            if (!fields->m_records[i].done) return fields->m_runs[i].first;
        }
        return -1;
    }

    // Demande à aller sur la start pos d'une borne, dès que le jeu tourne.
    void objGoTo(int bound) {
        m_fields->m_switchTo = bound;
        m_fields->m_goNext = false;
    }

    void objApplySwitch(float) {
        auto fields = m_fields.self();
        int bound = fields->m_switchTo;
        if (bound < 0 || m_isPaused) return; // en pause : on le fera à la reprise
        fields->m_switchTo = -1;
        if (bound > static_cast<int>(fields->m_starts.size())) return;

        StartPosObject* target = nullptr; // nullptr = début du niveau
        if (bound > 0) target = fields->m_starts[bound - 1].data();
        this->switchToStartPosObject(target); // la fonction du jeu lui-même
        this->objStartAttempt();
    }

    // ----- Mise en place -----

    void objSetup() {
        if (m_level->isPlatformer()) return;
        auto fields = m_fields.self();

        // Les niveaux récents comptent en temps, les anciens en distance.
        fields->m_mode = m_level->m_timestamp > 0 ? PercentMode::Ticks : PercentMode::Distance;

        std::vector<StartPosObject*> found;
        std::vector<float> percents;
        for (auto object : CCArrayExt<GameObject*>(m_objects)) {
            if (object->m_objectID != 31) continue; // 31 = start pos
            auto startPos = static_cast<StartPosObject*>(object);
            if (startPos->m_startSettings && startPos->m_startSettings->m_disableStartPos) continue;
            found.push_back(startPos);
            percents.push_back(this->objPercent(startPos, fields->m_mode));
        }

        auto usable = obj100::usableStarts(percents);
        if (usable.empty()) return; // pas de start pos : le mod ne fait rien

        fields->m_bounds = { 0.f };
        fields->m_boundKeys = { "0" };
        for (auto index : usable) {
            fields->m_starts.emplace_back(found[index]);
            fields->m_bounds.push_back(percents[index]);
            fields->m_boundKeys.push_back(this->objBoundKey(found[index]));
        }
        fields->m_bounds.push_back(100.f);
        fields->m_boundKeys.push_back("100");
        fields->m_runs = obj100::makeRuns(static_cast<int>(fields->m_bounds.size()));

        int levelID = m_level->m_levelID.value();
        fields->m_saveKey = levelID > 0
            ? fmt::format("v2-level-{}", levelID)
            : fmt::format("v2-local-{}", std::string(m_level->m_levelName));
        this->objLoad();

        auto label = CCLabelBMFont::create("", "bigFont.fnt");
        label->setScale(0.3f);
        label->setOpacity(180);
        label->setAnchorPoint({ 0.f, 0.f });
        label->setPosition({ 6.f, 6.f });
        label->setVisible(Mod::get()->getSettingValue<bool>("show-label"));
        label->setID("status-label"_spr);
        CCNode* parent = this;
        if (m_uiLayer) parent = m_uiLayer;
        parent->addChild(label, 100);
        fields->m_label = label;

        this->objStartAttempt();
        if (Mod::get()->getSettingValue<bool>("auto-next")) fields->m_switchTo = this->objNextBound();
    }

    // ----- Fonctions du jeu modifiées -----

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        this->objSetup();
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (!this->objActive()) return;

        auto fields = m_fields.self();
        if (fields->m_goNext && !m_isPracticeMode) {
            fields->m_goNext = false;
            fields->m_switchTo = this->objNextBound();
        }
        this->objStartAttempt();
    }

    // Changer de start pos avec le menu du jeu passe par ici.
    void resetLevelFromStart() {
        PlayLayer::resetLevelFromStart();
        if (this->objActive()) this->objStartAttempt();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        // m_started : le jeu lui-même dit que la partie a commencé.
        if (!this->objActive() || !m_started) return;

        auto fields = m_fields.self();
        if (m_ignoreDamage) fields->m_cheated = true;
        if (fields->m_switchTo >= 0 && !m_isPaused) {
            // À l'image suivante, pour ne pas relancer le niveau en plein calcul.
            this->scheduleOnce(schedule_selector(ObjPlayLayer::objApplySwitch), 0.f);
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);
        // Le jeu appelle aussi ceci sans mort réelle (contrôle au départ).
        if (this->objActive() && player && player->m_isDead) {
            this->objEndAttempt(this->getCurrentPercent());
        }
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        if (this->objActive()) this->objEndAttempt(100.f);
    }
};

// La partie en cours, si le mod y est actif (niveau avec start pos).
static ObjPlayLayer* activePlayLayer() {
    auto playLayer = static_cast<ObjPlayLayer*>(PlayLayer::get());
    if (playLayer && playLayer->objActive()) return playLayer;
    return nullptr;
}

// La fenêtre du menu pause : les étapes et leurs runs.
class RunsPopup : public geode::Popup {
public:
    static RunsPopup* create() {
        auto popup = new RunsPopup();
        if (popup->build()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }

protected:
    struct Row {
        int run;
        CCLabelBMFont* name;
        CCLabelBMFont* info;
    };

    int m_stage = 1; // étape affichée
    CCLabelBMFont* m_status = nullptr;
    ScrollLayer* m_list = nullptr;
    std::vector<Row> m_rows;

    bool build() {
        auto playLayer = activePlayLayer();
        if (!playLayer || !Popup::init(380.f, 270.f)) return false;

        int open = playLayer->objOpenStage();
        m_stage = open > 0 ? open : playLayer->objStageCount();

        this->addArrow(-1, { -105.f, -20.f });
        this->addArrow(1, { 105.f, -20.f });

        m_status = CCLabelBMFont::create("", "bigFont.fnt");
        m_mainLayer->addChildAtPosition(m_status, Anchor::Top, { 0.f, -46.f });

        auto shade = CCScale9Sprite::create("square02b_001.png");
        shade->setColor({ 0, 0, 0 });
        shade->setOpacity(80);
        shade->setContentSize({ 350.f, 170.f });
        m_mainLayer->addChildAtPosition(shade, Anchor::Center, { 0.f, -6.f });

        m_list = ScrollLayer::create(CCSize{ 340.f, 162.f });
        m_list->m_contentLayer->setLayout(ScrollLayer::createDefaultListLayout(3.f));
        m_list->setPosition({ 20.f, 48.f });
        m_mainLayer->addChild(m_list);

        this->addButton("Etape en cours", menu_selector(RunsPopup::onCurrent), { -70.f, 22.f });
        this->addButton("Reset", menu_selector(RunsPopup::onReset), { 100.f, 22.f });

        this->showStage();
        return true;
    }

    void addArrow(int step, CCPoint offset) {
        auto sprite = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        sprite->setScale(0.5f);
        sprite->setFlipX(step > 0); // la flèche du jeu pointe vers la gauche
        auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(RunsPopup::onArrow));
        button->setTag(step);
        m_buttonMenu->addChildAtPosition(button, Anchor::Top, offset);
    }

    void addButton(char const* caption, SEL_MenuHandler handler, CCPoint offset) {
        auto sprite = ButtonSprite::create(caption, "goldFont.fnt", "GJ_button_01.png", 0.8f);
        sprite->setScale(0.7f);
        m_buttonMenu->addChildAtPosition(
            CCMenuItemSpriteExtra::create(sprite, this, handler), Anchor::Bottom, offset
        );
    }

    // Une ligne : case à cocher, run, essais et record, bouton pour y aller.
    CCNode* makeRow(ObjPlayLayer* playLayer, int run, bool locked) {
        auto row = CCNode::create();
        row->setContentSize({ 336.f, 34.f });

        auto shade = CCScale9Sprite::create("square02b_001.png");
        shade->setColor({ 0, 0, 0 });
        shade->setOpacity(60);
        shade->setContentSize({ 336.f, 34.f });
        shade->setPosition({ 168.f, 17.f });
        row->addChild(shade);

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        row->addChild(menu);

        auto check = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(RunsPopup::onCheck), 0.65f
        );
        check->toggle(playLayer->objRecord(run).done);
        check->setEnabled(!locked);
        check->setTag(run);
        check->setPosition({ 20.f, 17.f });
        menu->addChild(check);

        auto name = CCLabelBMFont::create("", "bigFont.fnt");
        name->setAnchorPoint({ 0.f, 0.5f });
        name->setPosition({ 42.f, 22.f });
        name->setScale(0.42f);
        row->addChild(name);

        auto info = CCLabelBMFont::create("", "chatFont.fnt");
        info->setAnchorPoint({ 0.f, 0.5f });
        info->setPosition({ 42.f, 8.f });
        info->setScale(0.6f);
        row->addChild(info);

        auto play = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
        play->setScale(0.3f);
        auto button = CCMenuItemSpriteExtra::create(play, this, menu_selector(RunsPopup::onPlay));
        button->setTag(run);
        button->setPosition({ 314.f, 17.f });
        menu->addChild(button);

        m_rows.push_back({ run, name, info });
        return row;
    }

    // Reconstruit la liste pour l'étape affichée.
    void showStage() {
        auto playLayer = activePlayLayer();
        if (!playLayer) return;
        int open = playLayer->objOpenStage();
        bool locked = open > 0 && m_stage > open;

        m_list->m_contentLayer->removeAllChildren();
        m_rows.clear();
        for (int run : playLayer->objRunsOfStage(m_stage)) {
            m_list->m_contentLayer->addChild(this->makeRow(playLayer, run, locked));
        }
        m_list->m_contentLayer->updateLayout();
        m_list->scrollToTop();
        this->updateTexts();
    }

    // Le titre, l'état de l'étape et le texte de chaque run.
    void updateTexts() {
        auto playLayer = activePlayLayer();
        if (!playLayer) return;
        int open = playLayer->objOpenStage();

        this->setTitle(fmt::format("Etape {} / {}", m_stage, playLayer->objStageCount()));

        int done = 0;
        for (auto const& row : m_rows) {
            auto record = playLayer->objRecord(row.run);
            if (record.done) done++;
            row.name->setString(playLayer->objRunText(row.run).c_str());
            row.name->setColor(record.done ? ccColor3B{ 90, 255, 90 } : ccColor3B{ 255, 255, 255 });

            std::string info = "Pas encore essaye";
            if (record.tries > 0) {
                info = fmt::format(
                    "Essais : {}    Record : {} - {}", record.tries,
                    obj100::percentText(record.bestFrom), obj100::percentText(record.bestTo)
                );
            }
            row.info->setString(info.c_str());
        }

        std::string status = "Terminee";
        ccColor3B color{ 90, 255, 90 };
        if (open > 0 && m_stage > open) {
            status = fmt::format("Verrouillee : finis d'abord l'etape {}", open);
            color = { 255, 110, 110 };
        }
        else if (open == m_stage) {
            status = fmt::format("En cours : {}/{} runs reussis", done, m_rows.size());
            color = { 255, 230, 80 };
        }
        m_status->setString(status.c_str());
        m_status->setColor(color);
        m_status->setScale(0.35f);
    }

    void onArrow(CCObject* sender) {
        auto playLayer = activePlayLayer();
        if (!playLayer) return;
        int count = playLayer->objStageCount();
        m_stage = (m_stage - 1 + sender->getTag() + count) % count + 1;
        this->showStage();
    }

    void onCurrent(CCObject*) {
        auto playLayer = activePlayLayer();
        if (!playLayer || playLayer->objOpenStage() == 0) return;
        m_stage = playLayer->objOpenStage();
        this->showStage();
    }

    // Cocher ou décocher un run à la main.
    void onCheck(CCObject* sender) {
        auto playLayer = activePlayLayer();
        if (!playLayer) return;
        playLayer->objToggle(sender->getTag());
        this->updateTexts();
    }

    // Aller jouer ce run : on ferme tout et le jeu reprend sur sa start pos.
    void onPlay(CCObject* sender) {
        auto playLayer = activePlayLayer();
        if (!playLayer) return;
        playLayer->objGoTo(playLayer->objRunStart(sender->getTag()));
        auto pause = CCScene::get()->getChildByType<PauseLayer>(0);
        this->onClose(nullptr);
        if (pause) pause->onResume(nullptr);
    }

    void onReset(CCObject*) {
        createQuickPopup(
            "Reset", "Effacer ta progression sur ce niveau ?", "Non", "Oui",
            [self = Ref(this)](FLAlertLayer*, bool yes) {
                if (!yes) return;
                if (auto playLayer = activePlayLayer()) {
                    playLayer->objReset();
                    self->m_stage = 1;
                    self->showStage();
                }
            }
        );
    }
};

class $modify(ObjPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        if (!activePlayLayer()) return;

        // Un seul bouton, en bas à droite, pour ne rien cacher du menu du jeu.
        auto sprite = ButtonSprite::create("Etapes");
        sprite->setScale(0.5f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(ObjPauseLayer::onObjOpen)
        );
        float right = CCDirector::get()->getWinSize().width;
        button->setPosition({ right - 8.f - button->getContentSize().width / 2.f, 22.f });

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setID("pause-menu"_spr);
        menu->addChild(button);
        this->addChild(menu, 20);
    }

    void onObjOpen(CCObject*) {
        if (auto popup = RunsPopup::create()) popup->show();
    }
};
