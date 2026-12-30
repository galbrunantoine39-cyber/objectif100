// Objectif 100 : fait faire chaque start pos jusqu'à 100 %, une par une.

#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "Plan.hpp"

using namespace geode::prelude;

class $modify(ObjPlayLayer, PlayLayer) {
    struct Fields {
        std::vector<obj100::Run> m_plan;
        std::vector<std::pair<float, Ref<StartPosObject>>> m_starts;
        std::set<std::string> m_done;
        std::string m_saveKey;
        CCLabelBMFont* m_label = nullptr;
        int m_current = -1;           // objectif en cours, -1 = tout est fait
        float m_attemptFrom = -1.f;   // départ de la tentative, -1 = elle ne compte pas
        bool m_blitzkrieg = false;
        bool m_switchOnReset = false; // changer de start pos au prochain redémarrage
        bool m_switchNow = false;     // changer de start pos dès que le jeu tourne
    };

    // ----- Outils -----

    bool objActive() {
        return !m_fields->m_plan.empty();
    }

    bool objAutoSwitch() {
        return Mod::get()->getSettingValue<bool>("auto-switch");
    }

    float objPercentAt(CCPoint position) {
        float percent = 0.f;
        // Les niveaux récents mesurent le pourcentage en temps, les anciens en distance.
        if (m_level->m_timestamp > 0) {
            float total = this->timeForPos({ m_levelLength, 0.f }, 0, 0, true, 0);
            if (total > 0.f) {
                percent = this->timeForPos(position, 0, 0, true, 0) / total * 100.f;
            }
        }
        else if (m_levelLength > 0.f) {
            percent = position.x / m_levelLength * 100.f;
        }
        return std::clamp(percent, 0.f, 100.f);
    }

    // La start pos la plus proche d'un pourcentage (nullptr = début du niveau).
    StartPosObject* objStartPosFor(float percent) {
        StartPosObject* best = nullptr;
        if (percent <= 0.f) return best;
        float bestGap = obj100::samePoint;
        for (auto& [startPercent, startPos] : m_fields->m_starts) {
            float gap = std::abs(startPercent - percent);
            if (gap < bestGap) {
                best = startPos;
                bestGap = gap;
            }
        }
        return best;
    }

    // ----- Textes -----

    std::string objRunText() {
        auto fields = m_fields.self();
        if (fields->m_current < 0) return "Tout est fait !";
        return obj100::runText(fields->m_plan[fields->m_current]);
    }

    std::string objStepText() {
        auto fields = m_fields.self();
        if (fields->m_current < 0) return fmt::format("{0} objectifs sur {0}", fields->m_plan.size());

        auto text = fmt::format("Objectif {} sur {}", fields->m_current + 1, fields->m_plan.size());
        if (fields->m_blitzkrieg) {
            text = fmt::format("Etape {} - {}", fields->m_plan[fields->m_current].stage, text);
        }
        return text;
    }

    std::string objStatus() {
        if (m_fields->m_current < 0) return "Objectif 100 : tout est fait !";
        return fmt::format("{} : {}", this->objStepText(), this->objRunText());
    }

    std::string objListText() {
        auto fields = m_fields.self();
        std::string text;
        int stage = 0;
        for (int i = 0; i < static_cast<int>(fields->m_plan.size()); ++i) {
            auto const& run = fields->m_plan[i];
            if (fields->m_blitzkrieg && run.stage != stage) {
                stage = run.stage;
                text += fmt::format("<cl>Etape {}</c>\n", stage);
            }
            char const* mark = "<cr>--</c>";
            if (fields->m_done.count(obj100::runKey(run))) mark = "<cg>OK</c>";
            else if (i == fields->m_current) mark = "<cy>A FAIRE</c>";
            text += fmt::format("{}   {}\n", obj100::runText(run), mark);
        }
        return text;
    }

    // ----- État -----

    void objRefresh() {
        auto fields = m_fields.self();
        fields->m_current = obj100::currentRun(fields->m_plan, fields->m_done);
        if (fields->m_label) fields->m_label->setString(this->objStatus().c_str());
    }

    void objSave() {
        auto fields = m_fields.self();
        Mod::get()->setSavedValue(
            fields->m_saveKey,
            std::vector<std::string>(fields->m_done.begin(), fields->m_done.end())
        );
    }

    void objSetup() {
        if (m_level->isPlatformer()) return;
        auto fields = m_fields.self();

        std::vector<float> percents;
        for (auto object : CCArrayExt<GameObject*>(m_objects)) {
            if (object->m_objectID != 31) continue; // 31 = start pos
            auto startPos = static_cast<StartPosObject*>(object);
            if (startPos->m_startSettings && startPos->m_startSettings->m_disableStartPos) continue;

            float percent = this->objPercentAt(startPos->getPosition());
            fields->m_starts.emplace_back(percent, startPos);
            percents.push_back(percent);
        }

        fields->m_blitzkrieg = Mod::get()->getSettingValue<bool>("blitzkrieg");
        fields->m_plan = obj100::makePlan(percents, fields->m_blitzkrieg);
        if (fields->m_plan.empty()) return; // pas de start pos : le mod ne fait rien

        int levelID = m_level->m_levelID.value();
        fields->m_saveKey = levelID > 0
            ? fmt::format("level-{}", levelID)
            : fmt::format("local-{}", std::string(m_level->m_levelName));
        auto saved = Mod::get()->getSavedValue<std::vector<std::string>>(fields->m_saveKey);
        fields->m_done.insert(saved.begin(), saved.end());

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

        this->objRefresh();
        this->objBeginAttempt();
        fields->m_switchNow = this->objAutoSwitch() && fields->m_current >= 0;
    }

    // ----- Tentatives -----

    void objBeginAttempt() {
        m_fields->m_attemptFrom = m_startPosObject
            ? this->objPercentAt(m_startPosObject->getPosition())
            : 0.f;
    }

    void objRegister(float reached) {
        auto fields = m_fields.self();
        if (!this->objActive()) return;
        if (m_isPracticeMode) fields->m_attemptFrom = -1.f; // le mode practice ne compte pas
        if (fields->m_attemptFrom < 0.f) return;

        int before = fields->m_current;
        if (!obj100::applyAttempt(fields->m_plan, fields->m_done, fields->m_attemptFrom, reached)) return;
        this->objSave();
        this->objRefresh();
        if (fields->m_current == before) return;

        std::string message = "Bravo, tout est fait !";
        if (fields->m_current >= 0) {
            message = "Bravo ! Maintenant : " + obj100::runText(fields->m_plan[fields->m_current]);
        }
        Notification::create(message, NotificationIcon::Success, 2.5f)->show();
        fields->m_switchOnReset = this->objAutoSwitch();
    }

    void objApplySwitch(float) {
        auto fields = m_fields.self();
        if (fields->m_current < 0) return;
        if (m_isPracticeMode) { // on le fera en sortant du mode practice
            fields->m_switchOnReset = true;
            return;
        }
        if (m_isPaused) { // on attendra la reprise
            fields->m_switchNow = true;
            return;
        }

        auto target = this->objStartPosFor(fields->m_plan[fields->m_current].from);
        if (target != m_startPosObject) {
            this->switchToStartPosObject(target); // la fonction du jeu lui-même
            this->objBeginAttempt();
        }
    }

    // ----- Boutons de la fenêtre du mod -----

    void objChanged() {
        this->objSave();
        this->objRefresh();
        m_fields->m_switchOnReset = false;
        m_fields->m_switchNow = this->objAutoSwitch();
    }

    void objSkip() {
        auto fields = m_fields.self();
        if (fields->m_current < 0) return;
        fields->m_done.insert(obj100::runKey(fields->m_plan[fields->m_current]));
        this->objChanged();
    }

    void objBack() {
        auto fields = m_fields.self();
        int target = fields->m_current - 1;
        if (fields->m_current < 0) target = static_cast<int>(fields->m_plan.size()) - 1;
        if (target < 0) return;
        fields->m_done.erase(obj100::runKey(fields->m_plan[target]));
        this->objChanged();
    }

    void objReset() {
        m_fields->m_done.clear();
        this->objChanged();
    }

    // ----- Fonctions du jeu modifiées -----

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        this->objSetup();
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (!this->objActive()) return;

        this->objBeginAttempt();
        if (m_fields->m_switchOnReset) {
            m_fields->m_switchOnReset = false;
            m_fields->m_switchNow = true;
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto fields = m_fields.self();
        // m_started : le jeu lui-même dit que la partie a commencé.
        if (!this->objActive() || !m_started) return;
        if (m_isPracticeMode) fields->m_attemptFrom = -1.f;

        if (fields->m_switchNow) {
            fields->m_switchNow = false;
            // À l'image suivante, pour ne pas relancer le niveau en plein calcul.
            this->scheduleOnce(schedule_selector(ObjPlayLayer::objApplySwitch), 0.f);
        }

        // Objectifs qui s'arrêtent avant 100 % (mode Blitzkrieg) : validés au passage.
        if (fields->m_current < 0 || fields->m_attemptFrom < 0.f) return;
        auto const& run = fields->m_plan[fields->m_current];
        if (run.to >= 100.f || fields->m_attemptFrom >= run.from + obj100::samePoint) return;
        if (m_player1->m_isDead) return;

        float percent = this->getCurrentPercent();
        if (percent >= run.to) this->objRegister(percent);
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        this->objRegister(100.f);
    }
};

// La partie en cours, si le mod y est actif (niveau avec start pos).
static ObjPlayLayer* activePlayLayer() {
    auto playLayer = static_cast<ObjPlayLayer*>(PlayLayer::get());
    if (playLayer && playLayer->objActive()) return playLayer;
    return nullptr;
}

// La petite fenêtre du mod, ouverte depuis le menu pause.
class ObjPopup : public geode::Popup {
public:
    static ObjPopup* create() {
        auto popup = new ObjPopup();
        if (popup->build()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }

protected:
    CCLabelBMFont* m_run = nullptr;
    CCLabelBMFont* m_step = nullptr;

    bool build() {
        if (!Popup::init(340.f, 160.f)) return false;
        this->setTitle("Objectif 100");

        m_run = CCLabelBMFont::create("", "bigFont.fnt");
        m_mainLayer->addChildAtPosition(m_run, Anchor::Center, { 0.f, 16.f });
        m_step = CCLabelBMFont::create("", "goldFont.fnt");
        m_step->setScale(0.6f);
        m_mainLayer->addChildAtPosition(m_step, Anchor::Center, { 0.f, -12.f });

        auto menu = CCMenu::create();
        menu->ignoreAnchorPointForPosition(false);
        menu->setContentSize({ 320.f, 30.f });
        menu->setLayout(RowLayout::create()->setGap(8.f));
        this->addButton(menu, "Retour", menu_selector(ObjPopup::onBack));
        this->addButton(menu, "Passer", menu_selector(ObjPopup::onSkip));
        this->addButton(menu, "Liste", menu_selector(ObjPopup::onList));
        this->addButton(menu, "Reset", menu_selector(ObjPopup::onReset));
        menu->updateLayout();
        m_mainLayer->addChildAtPosition(menu, Anchor::Bottom, { 0.f, 30.f });

        this->refresh();
        return true;
    }

    void addButton(CCMenu* menu, char const* caption, SEL_MenuHandler handler) {
        auto sprite = ButtonSprite::create(caption, "goldFont.fnt", "GJ_button_01.png", 0.8f);
        sprite->setScale(0.7f);
        menu->addChild(CCMenuItemSpriteExtra::create(sprite, this, handler));
    }

    void refresh() {
        if (auto playLayer = activePlayLayer()) {
            m_run->setString(playLayer->objRunText().c_str());
            m_step->setString(playLayer->objStepText().c_str());
        }
    }

    void onBack(CCObject*) {
        if (auto playLayer = activePlayLayer()) {
            playLayer->objBack();
            this->refresh();
        }
    }

    void onSkip(CCObject*) {
        if (auto playLayer = activePlayLayer()) {
            playLayer->objSkip();
            this->refresh();
        }
    }

    void onList(CCObject*) {
        if (auto playLayer = activePlayLayer()) {
            FLAlertLayer::create(
                nullptr, "Objectifs", playLayer->objListText(),
                "OK", nullptr, 320.f, true, 220.f, 1.f
            )->show();
        }
    }

    void onReset(CCObject*) {
        createQuickPopup(
            "Recommencer", "Effacer ta progression sur ce niveau ?", "Non", "Oui",
            [self = Ref(this)](FLAlertLayer*, bool yes) {
                if (!yes) return;
                if (auto playLayer = activePlayLayer()) {
                    playLayer->objReset();
                    self->refresh();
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
        auto sprite = ButtonSprite::create("Objectif");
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
        if (auto popup = ObjPopup::create()) popup->show();
    }
};
