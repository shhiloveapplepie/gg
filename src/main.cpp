#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <algorithm>
#include <limits>

using namespace geode::prelude;

namespace {
	constexpr float GROUND_OFFSET = 90.0f;
	constexpr float UNITS_PER_BLOCK = 30.0f;

	bool useBlocks() {
		return Mod::get()->getSettingValue<bool>("use-blocks");
	}

	CCPoint getAnchor(CCArray* objs, bool firstObject) {
		if (firstObject) {
			return static_cast<GameObject*>(objs->objectAtIndex(0))->getPosition();
		}
		float minX = std::numeric_limits<float>::max();
		float minY = std::numeric_limits<float>::max();
		float maxX = std::numeric_limits<float>::lowest();
		float maxY = std::numeric_limits<float>::lowest();
		for (auto obj : CCArrayExt<GameObject*>(objs)) {
			auto p = obj->getPosition();
			minX = std::min(minX, p.x);
			minY = std::min(minY, p.y);
			maxX = std::max(maxX, p.x);
			maxY = std::max(maxY, p.y);
		}
		return { (minX + maxX) * 0.5f, (minY + maxY) * 0.5f };
	}

	std::string fmtCoord(float v) {
		if (useBlocks()) v /= UNITS_PER_BLOCK;
		return fmt::format("{}", v);
	}
}

class GoToPopup : public Popup {
protected:
	EditorUI* m_editorUI = nullptr;
	TextInput* m_xInput = nullptr;
	TextInput* m_yInput = nullptr;
	CCMenuItemToggler* m_relativeToggle = nullptr;
	CCMenuItemToggler* m_firstObjectToggle = nullptr;

	bool init(EditorUI* editorUI) {
		if (!Popup::init(280.f, 220.f)) return false;
		m_editorUI = editorUI;
		this->setTitle("Go To Position");

		std::string unitName = useBlocks() ? "blocks" : "units";
		std::string startX = "0";
		std::string startY = "0";
		if (auto objs = editorUI->getSelectedObjects(); objs && objs->count() > 0) {
			auto anchor = getAnchor(objs, false);
			startX = fmtCoord(anchor.x);
			startY = fmtCoord(anchor.y - GROUND_OFFSET);
		}

		auto xLabel = CCLabelBMFont::create(fmt::format("X ({})", unitName).c_str(), "goldFont.fnt");
		xLabel->setScale(0.6f);
		m_mainLayer->addChildAtPosition(xLabel, Anchor::Center, { -75.f, 55.f });
		m_xInput = TextInput::create(120.f, "X", "bigFont.fnt");
		m_xInput->setCommonFilter(CommonFilter::Float);
		m_xInput->setMaxCharCount(16);
		m_xInput->setString(startX);
		m_mainLayer->addChildAtPosition(m_xInput, Anchor::Center, { 40.f, 55.f });

		auto yLabel = CCLabelBMFont::create(fmt::format("Y ({})", unitName).c_str(), "goldFont.fnt");
		yLabel->setScale(0.6f);
		m_mainLayer->addChildAtPosition(yLabel, Anchor::Center, { -75.f, 20.f });
		m_yInput = TextInput::create(120.f, "Y", "bigFont.fnt");
		m_yInput->setCommonFilter(CommonFilter::Float);
		m_yInput->setMaxCharCount(16);
		m_yInput->setString(startY);
		m_mainLayer->addChildAtPosition(m_yInput, Anchor::Center, { 40.f, 20.f });

		m_relativeToggle = CCMenuItemToggler::createWithStandardSprites(this, nullptr, 0.55f);
		m_buttonMenu->addChildAtPosition(m_relativeToggle, Anchor::Center, { -100.f, -15.f });
		auto relLabel = CCLabelBMFont::create("Relative (offset)", "bigFont.fnt");
		relLabel->setScale(0.38f);
		relLabel->setAnchorPoint({ 0.f, 0.5f });
		m_buttonMenu->addChildAtPosition(relLabel, Anchor::Center, { -82.f, -15.f });

		m_firstObjectToggle = CCMenuItemToggler::createWithStandardSprites(this, nullptr, 0.55f);
		m_buttonMenu->addChildAtPosition(m_firstObjectToggle, Anchor::Center, { -100.f, -42.f });
		auto firstLabel = CCLabelBMFont::create("Anchor: first object", "bigFont.fnt");
		firstLabel->setScale(0.38f);
		firstLabel->setAnchorPoint({ 0.f, 0.5f });
		m_buttonMenu->addChildAtPosition(firstLabel, Anchor::Center, { -82.f, -42.f });

		auto applyBtn = CCMenuItemSpriteExtra::create(
			ButtonSprite::create("Move!"), this, menu_selector(GoToPopup::onApply));
		m_buttonMenu->addChildAtPosition(applyBtn, Anchor::Bottom, { 0.f, 30.f });

		return true;
	}

	void onApply(CCObject*) {
		auto objs = m_editorUI->getSelectedObjects();
		if (!objs || objs->count() == 0) {
			Notification::create("Select at least one object first", NotificationIcon::Error)->show();
			return;
		}

		auto xRes = utils::numFromString<float>(m_xInput->getString());
		auto yRes = utils::numFromString<float>(m_yInput->getString());
		if (!xRes.isOk() || !yRes.isOk()) {
			Notification::create("Invalid X or Y value", NotificationIcon::Error)->show();
			return;
		}

		float scale = useBlocks() ? UNITS_PER_BLOCK : 1.0f;
		float vx = xRes.unwrap() * scale;
		float vy = yRes.unwrap() * scale;

		CCPoint delta;
		if (m_relativeToggle->isToggled()) {
			delta = ccp(vx, vy);
		} else {
			auto anchor = getAnchor(objs, m_firstObjectToggle->isToggled());
			CCPoint target = { vx, vy + GROUND_OFFSET };
			delta = target - anchor;
		}

		for (auto obj : CCArrayExt<GameObject*>(objs)) {
			m_editorUI->moveObject(obj, delta);
		}

		m_editorUI->updateButtons();
		this->onClose(nullptr);
	}

public:
	static GoToPopup* create(EditorUI* editorUI) {
		auto ret = new GoToPopup();
		if (ret->init(editorUI)) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}
};

class $modify(GoToEditorUI, EditorUI) {
	bool init(LevelEditorLayer* editorLayer) {
		if (!EditorUI::init(editorLayer)) return false;

		auto winSize = CCDirector::sharedDirector()->getWinSize();
		float offsetY = static_cast<float>(Mod::get()->getSettingValue<double>("button-offset-y"));

		auto menu = CCMenu::create();
		menu->setPosition({ 0.f, 0.f });
		menu->setID("go-to-position-menu"_spr);

		auto spr = CircleButtonSprite::create(
			CCLabelBMFont::create("XY", "bigFont.fnt"),
			CircleBaseColor::Green,
			CircleBaseSize::Small);
		auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GoToEditorUI::onGoToPosition));
		btn->setID("go-to-position-button"_spr);
		btn->setPosition({ winSize.width - 30.f, winSize.height * 0.5f + offsetY });
		menu->addChild(btn);

		this->addChild(menu, 100);
		return true;
	}

	void onGoToPosition(CCObject*) {
		GoToPopup::create(this)->show();
	}
};
