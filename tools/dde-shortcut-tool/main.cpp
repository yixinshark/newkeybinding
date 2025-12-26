#include <QCoreApplication>

#include "commandparser.h"
#include "audiocontroller.h"
#include "displaycontroller.h"
#include "touchpadcontroller.h"
#include "powercontroller.h"
#include "kbdlightcontroller.h"
#include "mediaplayercontroller.h"
#include "lockkeycontroller.h"
#include "launchcontroller.h"
#include "networkcontroller.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName("dde-shortcut-tool");
    app.setApplicationVersion("1.0.0");

    CommandParser parser;
    
    // 注册所有控制器
    parser.registerController(new AudioController);
    parser.registerController(new DisplayController);
    parser.registerController(new TouchPadController);
    parser.registerController(new PowerController);
    parser.registerController(new KbdLightController);
    parser.registerController(new MediaPlayerController);
    parser.registerController(new LockKeyController); // NumLock，CapsLock
    parser.registerController(new LaunchController);
    parser.registerController(new NetworkController);

    // 执行命令并返回结果
    return parser.run(argc, argv);
}
