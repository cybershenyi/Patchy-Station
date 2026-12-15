#include "ui/focus_radio.hpp"
#include "ui/focus_radio_script.hpp"
#include "ui/localization.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMainWindow>
#include <QPointer>
#include <QStandardPaths>
#include <QStatusBar>
#include <QUrlQuery>
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>

namespace patchy::ui {
namespace {
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

class Player final : public QObject {
public:
  explicit Player(QMainWindow& owner) : QObject(&owner), window(owner) { setObjectName("focusNativeRadio"); }
  ~Player() override { if (controller) controller->Close(); }
  void failed() {
    window.statusBar()->showMessage(LocalizationManager::instance().current_language().startsWith("zh")
        ? QStringLiteral("无法启动 WebView2 音乐播放器，请检查 WebView2 Runtime。")
        : QStringLiteral("Could not start the music player. Check the WebView2 Runtime."), 6000);
  }
  bool open(const QUrl& page) {
    const QUrl source(page.fragment());
    const auto id = QUrlQuery(source).queryItemValue("id");
    bool valid = false;
    id.toULongLong(&valid);
    if (!valid) return false;
    const auto embed = QStringLiteral("https://music.163.com/outchain/player?type=%1&id=%2&auto=0&height=430")
        .arg(source.path() == "/djradio" ? 4 : 0).arg(id);
    const auto cache = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/MusicWebView";
    const auto hwnd = reinterpret_cast<HWND>(window.winId());
    QPointer<Player> guard(this);
    auto environmentReady = Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
      [guard, hwnd, embed, page](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
        if (!guard) return S_OK;
        if (FAILED(result) || !env) { guard->failed(); return S_OK; }
        auto ready = Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
          [guard, embed, page](HRESULT res, ICoreWebView2Controller* ctrl) -> HRESULT {
            if (!guard) return S_OK;
            if (FAILED(res) || !ctrl) { guard->failed(); return S_OK; }
            guard->controller = ctrl;
            if (FAILED(ctrl->get_CoreWebView2(&guard->web))) { guard->failed(); return S_OK; }
            ctrl->put_Bounds(RECT{-441,0,-1,430});
            auto script = QStringLiteral("if (location.origin === 'https://music.163.com' && window === top) {")
                + radio_page_script(page) + QStringLiteral(R"JS(
                if (navigator.mediaSession) {
                  for (const [action, fn] of Object.entries({
                    play: () => document.querySelector('#player [data-action=play]')?.click(),
                    pause: () => document.querySelector('#player [data-action=pause]')?.click(),
                    seekto: e => window.patchyRadioSeek?.(e.seekTime)
                  })) { try { navigator.mediaSession.setActionHandler(action, fn); } catch {} }
                } })JS");
            auto installed = Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>(
              [guard, embed](HRESULT hr, LPCWSTR) -> HRESULT {
                if (guard && (FAILED(hr) || FAILED(guard->web->Navigate(embed.toStdWString().c_str())))) guard->failed();
                return S_OK;
              });
            if (FAILED(guard->web->AddScriptToExecuteOnDocumentCreated(script.toStdWString().c_str(), installed.Get()))) guard->failed();
            return S_OK;
          });
        if (FAILED(env->CreateCoreWebView2Controller(hwnd, ready.Get()))) guard->failed();
        return S_OK;
      });
    return SUCCEEDED(CreateCoreWebView2EnvironmentWithOptions(nullptr,cache.toStdWString().c_str(),nullptr,environmentReady.Get()));
  }
  void run(const QString& script, std::function<void(QJsonValue)> reply = {}) {
    if (!web) { if (reply) reply({}); return; }
    const auto complete = Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
      [guard=QPointer<Player>(this), reply](HRESULT result, LPCWSTR raw) -> HRESULT {
        if (guard && reply) {
          const auto data = SUCCEEDED(result) && raw ? QString::fromWCharArray(raw).toUtf8() : QByteArray("null");
          reply(QJsonDocument::fromJson("[" + data + "]").array().at(0));
        }
        return S_OK;
      });
    if (FAILED(web->ExecuteScript(script.toStdWString().c_str(),complete.Get())) && reply) reply({});
  }
  QMainWindow& window;
  ComPtr<ICoreWebView2Controller> controller;
  ComPtr<ICoreWebView2> web;
};
Player* player(QMainWindow& window) {
  return static_cast<Player*>(window.findChild<QObject*>("focusNativeRadio",Qt::FindDirectChildrenOnly));
}
} // namespace
bool show_focus_radio(QMainWindow& window,const QUrl& page,const QString&) {
  delete player(window);
  auto* p = new Player(window);
  if (p->open(page)) return true;
  delete p;
  return false;
}
void set_focus_radio_playing(QMainWindow& window,bool on) {
  if (auto* p=player(window)) p->run(on ? "if(!window.patchyStartUnplayed?.()) document.querySelector('#player [data-action=play]')?.click()"
                                       : "window.patchyCancelTrackWait?.(); window.patchyFade?.(0,true)");
}
void control_focus_radio(QMainWindow& window,const QString& action) {
  auto* p=player(window);
  if (!p) return;
  if (action=="prev" || action=="next") p->run(QStringLiteral("window.patchyRadioStep?.(%1)").arg(action=="prev"?-1:1));
  else if (action.startsWith("track:")) {
    bool valid=false; const int index=action.mid(6).toInt(&valid);
    if (valid && index>=0) p->run(QStringLiteral("window.patchyRadioTrack?.(%1)").arg(index));
  } else if (action.startsWith("mode:")) {
    const auto mode=action.mid(5);
    if (QStringList{"sequence","repeat","one","shuffle"}.contains(mode)) p->run(QStringLiteral("window.patchyMode='%1'").arg(mode));
  }
}
void read_focus_radio_tracks(QMainWindow& window,std::function<void(QStringList,int)> callback) {
  if (auto* p=player(window)) p->run("window.patchyRadioTracks?.()",[callback](QJsonValue v) {
    const auto obj=v.toObject(); QStringList names;
    for (const auto& name : obj.value("names").toArray()) names.append(name.toString());
    callback(names,obj.value("current").toInt(-1));
  }); else callback({},-1);
}
void read_focus_radio_playback(QMainWindow& window,std::function<void(FocusRadioPlayback)> callback) {
  if (auto* p=player(window)) p->run("window.patchyRadioState?.()",[callback](QJsonValue v) {
    const auto obj=v.toObject();
    callback({qint64(obj.value("seconds").toDouble()),qint64(obj.value("duration").toDouble()),
              obj.value("track").toInt(-1),obj.value("playing").toBool(),obj.value("seekable").toBool()});
  }); else callback({});
}
void seek_focus_radio(QMainWindow& window,qint64 seconds,std::function<void(bool)> callback) {
  if (auto* p=player(window)) p->run(QStringLiteral("window.patchyRadioSeek?.(%1)").arg(std::max<qint64>(0,seconds)),
                                    [callback](QJsonValue v){callback(v.toBool());}); else callback(false);
}
void set_focus_radio_volume(QMainWindow& window,int volume) {
  if (auto* p=player(window)) p->run(QStringLiteral("window.patchyRadioVolume?.(%1/100)").arg(std::clamp(volume,0,100)));
}
} // namespace patchy::ui
