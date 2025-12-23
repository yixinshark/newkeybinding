## 配置文件

### 1.应用/系统提供快捷键配置dconfig文件

应用提供快捷键配置，每个快捷键提供一个dconfig配置，要求如下：

**配置文件字段说明：**

- `appName`: 应用程序名称
- `displayName`: 快捷键显示名称（同一应用下唯一，**此处需要提供翻译 **）
- `hotkey`: 按键组合，支持多个用逗号分隔（待定）
- `action`: 要执行的命令、D-Bus调用或者desktop的全路径
- `category`: 快捷键分类（system/app/custom，对应1,2,3）
- `enabled`: 是否启用（默认true）
- `modifiable`: 用户是否可以修改（应用提供配置默认true，系统快捷键不可修改的为false，如果不可修改，则不需要监听配置文件的变化）

**例子：**

````
{
  "magic": "dsg.config.meta",
  "version": "1.0",
  "contents": {
    "appName": {
      "value": "deepin-terminal",
      "serial": 0,
      "flags": [],
      "name": "appName",
      "name[zh_CN]": "提供快捷键应用名称",
      "description": "provide shutcut app name",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "displayName": {
      "value": "terminal",
      "serial": 0,
      "flags": [],
      "name": "shutcut",
      "name[zh_CN]": "终端",
      "name[zh_HK]": "快捷键名称",
      "name[zh_TW]": "快捷键名称",
      "name[en]": "terminal",
      "description": "shortcut key name",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "hotkey": {
      "value": ["<Control><Alt>T"],
      "serial": 0,
      "flags": [],
      "name": "hotkey",
      "name[zh_CN]": "按键组合",
      "description": "hotkey",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "action": {
      "value": ["/usr/lib/deepin-daemon/default-terminal"],
      "serial": 0,
      "flags": [],
      "name": "action",
      "name[zh_CN]": "执行命令",
      "description": "快捷键动作",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "category": {
      "value": 2,
      "serial": 0,
      "flags": [],
      "name": "category",
      "name[zh_CN]": "快捷键类别：应用",
      "description": "category",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "enabled": {
      "value": true,
      "serial": 0,
      "flags": [],
      "name": "enabled",
      "name[zh_CN]": "使能",
      "description": "是否启用快捷键",
      "permissions": "readonly",
      "visibility": "private"
    },
    "modifiable": {
      "value": true,
      "serial": 0,
      "flags": [],
      "name": "modifiable",
      "name[zh_CN]": "能否修改快捷键",
      "description": "能否修改快捷键",
      "permissions": "readonly",
      "visibility": "private"
    }
  }
}
````

### 2.用户自定义快捷键

1. 用户需要配置“名称”，“命令”（包括全路径二进制/dbus调用/desktop全路径），快捷键按键组合
2. 配置文件格式如上，有dconfig生成，不用处理翻译问题，displayName 显示用户输入的名称

### 3.系统快捷键，仅提示性快捷键

​如执行了音量减小/增大等，不需要快捷键服务执行具体功能操作的快捷键，只需要给出提示如OSD显示的快捷键，现有快捷键服务是通过按键判断，然后调用OSD dbus，新版改用如上配置文件，提前配置好对应按键需要显示的DBus调用。

