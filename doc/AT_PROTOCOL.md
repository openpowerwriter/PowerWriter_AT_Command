---
description: PowerWriter® AT Command
toc_max_heading_level: 6
keywords: [powerwriter®,PowerWriter AT,AT command,icworkshop,docs]
---
# AT 命令协议参考

本文描述 PowerWriter® AT 命令接口的帧结构、命令分类与字段定义。文档中心版本见
[PowerWriter AT 命令接口](https://docs.powerwriter.com/docs/powerwriter_for_arm/reference/ATCommand)。

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

> [!NOTE]
>
> **PWLINK2(含Lite)、PW400** 不支持当前页面所描述的功能，请留意。

> [!WARNING]
> I2C 透传、目标校验值读取与目标动作为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

## 1.1 概览{#base}

AT命令端口，支持从PowerWriter® 两端控制输入和输出，即 USB端口和扩展通用RX/TX 口输入和输入命令:

> [!NOTE]
>
> **PWX1** 不支持UART端口AT。

- USB-CDC ：用户可以通过USB-CDC 下发数据到PowerWriter® ，也可以通过PowerWriter® 支持的AT 命令控制PowerWriter® 的行为，读取状态或者数据，这种模式适合用户二次开发桌面软件来集成PowerWriter® 来控制生产流程。
- 硬件端UART（输出串口）：用户除了使用USB -CDC 来控制PowerWriter® 的行为之外，也可以将PowerWriter® 集成到硬件控制系统中来来控制PowerWriter® 的行为，数据上传和下载，这种模式适合脱离桌面系统的开发模式。
仓库地址：
```bash
#github
git clone https://github.com/openpowerwriter/PowerWriter_AT_Command.git
#gitee
git clone https://gitee.com/openpowerwriter/PowerWriter_AT_Command.git
```
## 1.2 AT 命令使能{#enable}

PowerWriter AT 默认关闭。请打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能，详见
[PowerWriter 文档中心](https://docs.powerwriter.com)。

## 1.3 AT 命令结构{#struct}

标准的AT 命令 以 "AT" 开头，以回车CR(LF) 作为结尾，返回的响应样式是<回车><换行><响应内容><回车><换行>, 为纯字符串终端响应模式，在PowerWriter® 上，由于部分接口需要发送大数据，以及数据加密需求，以及更好的实时性，降低通信带宽占用，综合权衡，**PowerWriter® 开放AT接口采用统一的二进制格式，以便提供更好的性能**，指令结构如下所示：

| frame header |  length  |  data  | crc32 |
| :----------: | :------: | :----: | :---: |
|    "PWAT"    | uint32_t | object | crc32 |

- frame header : 同步头信号，用于PowerWriter® 从流中获取 AT 命令，**四字节，无 ‘\0’ 结尾**。

- length:  命令帧长度，含：Frameheader、length、data、crc32。

- data:  object 类型，为命令实体数据，与对应的命令有关，具体请参考AT命令详情以及代码。

  data 的格式定义如下

  ```c
  typedef struct S_ATCmdObject{
      E_ATcmdType                 m_cmdType;          //Type                                
      uint32_t                    m_cmdSize;          //Size
      U_ATCmdProprety *           m_cmdPropretyp;     //Payload
  }S_ATCmdObject;
  ```

  m_cmdType: 表示命令类型，具体请参考E_ATcmdType的定义

  m_cmdSize：表示当前命令的有效数据长度（预留）

  U_ATCmdProprety ：表示当前命令的属性节点，每一个命令都有各自的属性节点，具体请参考 U_ATCmdProprety 的定义。

- crc32：命令帧的整帧校验值（frameheader、length、data）,参数配置：

  >   Polynomial        : 0x04C11DB7
  >
  >   Initial/Final remainder : 0xffffffff 
  >
  >   Input/Output reverse   : yes
  >

> [!NOTE]
>
> - 接口数据可选AES128CBC 加密，通讯密码需在PowerWriter® 端手动设置。
> - 纯命令行式 的AT 接口，请提交反馈。
> - data 节点在定义时，默认强制以**字节对齐**，这么做的目的是去除不同平台的编译器特性差异 (结构体填充)，会有一定的性能损失，为了弥补可能存在的性能损失（内存拷贝），所以在定义时尝试将属性节点默认对齐到 4字节（32位平台），实际上没有区别，但不能依赖编译器的默认特性。 
> - data 节点由于长度不统一，所以如果开启加密，将会检查 object 的总大小是否对齐到16 字节，如果没对齐，则会在尾部执行 Zero padding（某些开源的AES128CBC library 内部带了其他方式，如PKCS15，不依赖差异化特性是一个好的选择），故 m_cmdSize 实际可能小于 data 节点的长度，最多15个字节。

## 1.4 AT 命令分类{#cmd}

当前PowerWriter® AT 接口提供的操作接口如下：

```c
 // PowerWriter AT command type (与 powerwriter_at_type.h 一致)
    typedef enum E_ATCmdType
    {
        // Null command for reserved
        ATCmdNull = 0,

        // Query and configuration
        ATCmdGetWriterInfo = 1, // Get writer information
        ATCmdRspWriterInfo,     // Response writer information

        ATCmdGetWriterCfg, // Get writer configuration
        ATCmdRspWriterCfg, // Response writer configuration
        ATCmdSetWriterCfg, // Update writer configuration
        ATCmdSetBaudRate,  // Set AT hardware commander baudRate

        // Online mode target chip operation
        ATCmdConnectTarget = 100, // Connect target chip (manual operation)
        ATCmdGetTargetStatus,     // Get target chip status

        ATCmdGetTargetChipID, // Get target chip id
        ATCmdRspTargetChipID, // Response target chip id

        ATCmdReadTargetMemory, // Read target memory
        ATCmdRspTargetMemory,  // Response target memory content

        ATCmdEraseTarget,        // Erase target chip (full)
        ATCmdEraseTargetSectors, // Erase target sectors

        ATCmdWriteTargetMemoryPrepare, // Prepare to write target memory
        ATCmdWriteTargetMemory,        // Write target memory

        ATCmdReadTargetOptionByte,        // Read target option byte
        ATCmdRspTargetOptionByte,         // Response target option byte
        ATCmdWriteTargetVendorOptionByte, // Write vendor's default option byte to target
        ATCmdWriteTargetUserOptionByte,   // Write user's option byte to target
        ATCmdTargetReset,                 // Reset target

        // Offline mode target chip operation
        ATCmdGetProjectInfo = 200, // Get project info from PowerWriter
        ATCmdRspProjectInfo,       // Legacy project info response

        ATCmdLoadProject,     // Load project to PowerWriter
        ATCmdLoadProjectSend, // Load project to PowerWriter send package
        ATCmdDisableProject,  // Delete project from PowerWriter (Mark as invalid)

        ATCmdStartOffline,     // Start offline programming
        ATCmdGetOfflineStatus, // Get offline programming status

        ATCmdSwitchOfflineProject,          // Switch offline project (request, 207)
        ATCmdRspBlobObjectData = 207,       // Blob object response (response direction)
        ATCmdStartOfflineWithBarcode = 208, // Start offline programming with barcode

        // Benchmark instruction
        ATCmdFactoryRunSRAMFW = 300, // Load & run factory SRAM firmware
        ATCmdFactoryRunFlashFW,      // Load & run factory Flash firmware

        // Other command fields
        ATCmdBroadcast = 400, // Broadcast data
        ATCmdSleep = 500,     // Sleep (unchanged)

        // Extension command area (501+): chip/device-specific, not guaranteed
        // on all PowerWriter devices/firmware. Confirm support with technical
        // support before use.
        ATCmdI2cTransfer = 501,             // I2C pass-through transfer request (extension)
        ATCmdRspI2cTransfer,                // I2C pass-through transfer response (extension)
        ATCmdReadTargetChecksum = 503,      // Read target checksum request (extension)
        ATCmdRspTargetChecksum,             // Read target checksum response (extension)
        ATCmdTargetPowerOnReset = 505,      // Target PowerOnReset action request (extension)
        ATCmdRspTargetPowerOnReset,         // Target PowerOnReset action response (extension)
        ATCmdTargetEnterTestMode = 507,     // Enter target test mode action request (extension)
        ATCmdRspTargetEnterTestMode,        // Enter target test mode action response (extension)
        ATCmdBusRecover = 509,              // Bus recovery action request (extension)
        ATCmdRspBusRecover,                 // Bus recovery action response (extension)

        // State instruction
        ATCmdStatusOK = (PW_ENUM_MAX - 100), // Status Ok
        ATCmdStatusError,                    // Status error with error code
        ATCmdStatusProgress,                 // Status busy (progress)

        // Align to 4 bytes, compiler independent
        _ATCmdTypeMax = PW_ENUM_MAX
    } E_ATCmdType;
```

其中 `PW_ENUM_MAX = INT32_MAX`；`ATCmdI2cTransfer = 501`、`ATCmdRspI2cTransfer = 502`、
`ATCmdReadTargetChecksum = 503`、`ATCmdRspTargetChecksum = 504`、`ATCmdTargetPowerOnReset = 505`、
`ATCmdRspTargetPowerOnReset = 506`、`ATCmdTargetEnterTestMode = 507`、
`ATCmdRspTargetEnterTestMode = 508`、`ATCmdBusRecover = 509`、`ATCmdRspBusRecover = 510` 为扩展命令，
`ATCmdSleep = 500` 保持不变。具体协议字段见 1.4.5.2/1.4.5.3/1.4.5.4 节。

> [!NOTE]
>
> PowerWriter® 将对开发的指令进行更新和维护，具体请查阅仓库源码。

### 1.4.1 系统功能查询与配置{#query_config}

#### 1.4.1.1 查询PowerWriter®信息{#ATCmdGetWriterInfo}

ATCmdGetWriterInfo：

**调用参数**：无需参数，但有占位符(空结构体导致某些编译器警告)

```c
typedef struct S_ATCmdObject{
    union powerwriter_at_type{
        uint32_t m_placeholder; // An placeholder for empty structure
   }property;
}S_ATCmdGetWriterInfo;
```

m_placeholder：占位符

> [!NOTE]
>
> 一部分命令只有命令类型，无参数，均以 S_ATCmdObject 表示，不再重复描述。

**命令返回**：[ATCmdRspWriterInfo](#ATCmdRspWriterInfo)

#### 1.4.1.2 返回PowerWriter®信息{#ATCmdRspWriterInfo}

ATCmdRspWriterInfo：

**调用参数**：[ATCmdGetWriterInfo](#ATCmdGetWriterInfo)

**返回值：**

```c
typedef struct S_ATCmdRspWriterInfo
{
    uint8_t m_oem[PW_OEM_LENGTH]; // PowerWriter oem, such as PW200,PW300,PWLINK etc...
    uint8_t m_sn[PW_SN_LENGTH];   // PowerWriter sn, formated as "xxxxxxxxxxxx..."

    uint8_t m_hardwareVersion[PW_VERSION_LENGTH];   // PowerWriter hardware version, formated as "x.xx.xx"
    uint8_t m_bootloaderVersion[PW_VERSION_LENGTH]; // PowerWriter bootloader version, formated as "x.xx.xx"
    uint8_t m_interfaceVersion[PW_VERSION_LENGTH];  // PowerWriter interface version, formated as "x.xx.xx"
} S_ATCmdRspWriterInfo;
```

**m_oem**：PowerWriter® OEM 型号。

**m_sn**：PowerWriter® 序列号。

**m_hardwareVersion**: PowerWriter® 硬件版本。

**m_bootloaderVersion**: PowerWriter®  bootloader 版本。

**m_interfaceVersion**: PowerWriter®  接口固件版本。

#### 1.4.1.3 查询PowerWriter®配置{#ATCmdGetWriterCfg}

ATCmdGetWriterCfg：

**调用参数**：S_ATCmdObject。

**命令返回**：[ATCmdRspWriterCfg](#ATCmdRspWriterCfg)



#### 1.4.1.4 返回PowerWriter®配置{#ATCmdRspWriterCfg}

ATCmdRspWriterCfg：

**调用参数**：[ATCmdGetWriterCfg](#ATCmdGetWriterCfg)

**返回值：**

```c
// Target names
    typedef struct S_TargetName
    {
        uint8_t m_targetVendor[PW_TARGET_NAME_MAX]; // target chip vendor,such as 'nations' (注: 只能看，不能改)
        uint8_t m_targetSeries[PW_TARGET_NAME_MAX]; // target chip series,such as 'N32G020' (注: 只能看，不能改)
        uint8_t m_targetModel[PW_TARGET_NAME_MAX];  // target chip model,such as 'N32G020G5' (注: 只能看，不能改)
    } S_TargetName;

    // Base setting
    typedef struct S_BaseWriterCfg
    {
        uint8_t m_eraseType;      // Erase type: 0(no erase),1(chip erase),2(sector erase)
        uint8_t m_outputVextType; // Output VEXT: 0(1.8V),1(3.3V),2(5.0V),3(refer to external power supply)
        uint8_t m_clockType;      // Colok: 0(20Mhz fast mode),1(10Mhz default),2(5Mhz),3(2Mhz),4(1Mhz), etc ...
        uint8_t m_buzzerEnable;   // 0: disable 1: enable
        uint8_t m_obUpdateType;   // 0: No operation before programming, no operation after programming
                                  // 1: No operation is performed before programming, and user - defined OptionByte is 		written after flash programming
                                  // 2: Restore default values is performed before programming, no operation after programming.
                                  // 3: Restore default values is performed before programming, and user - defined OptionByte is written after flash programming

    } S_BaseWriterCfg;
    // Offline configure
    typedef struct S_OfflineWriterCfg
    {
        uint8_t m_limitOfNumberEnable;  // 0 : disable 1: enable    (注: 只能看，不能改)
        uint32_t m_limitOfNumber;       // Current remaining quantity (注: 只能看，不能改)
        uint8_t m_targetAutoEnable;     // 0: disable 1:enable
        uint16_t m_targetAutoInDebonce; // Target connected debonce time
        uint16_t m_chipAutoChkOut;      // Target disconnected debonce time
    } S_OfflineWriterCfg;
    // Output Ctrl configure
    typedef struct S_OutputCtrlWriterCfg
    {
        uint8_t m_disablePowerAP;    // 0 : disable 1:enable (Power off when programming is complete)
        uint8_t m_runAP;             // 0 : disbale 1:enable (Run when programming is complete)
        uint16_t m_poweronDebonce;   // Debonce the output power supply (ms)
        uint16_t m_powerdownDebonce; // Debonce the output power off (ms)
        uint8_t m_resetType;         // 0 : Keep low
                                     // 1 : Off, high resistance
                                     // 2 : Reset output then to off
    } S_OutputCtrlWriterCfg;

    // Writer configure for currrent project
    typedef struct S_ATCmdWriterCfg
    {
        S_TargetName m_targetName;             // Target names
        S_BaseWriterCfg m_baseCfg;             // Base config
        S_OfflineWriterCfg m_offlineCfg;       // Offline configure
        S_OutputCtrlWriterCfg m_outputCtrlCfg; // Output control configure
    } S_ATCmdRspWriterCfg, S_ATCmdSetWriterCfg;
```

#### 1.4.1.4 更新PowerWriter®配置{#ATCmdSetWriterCfg}

ATCmdSetWriterCfg

**调用参数**：S_ATCmdSetWriterCfg，同 [ATCmdRspWriterCfg](#ATCmdRspWriterCfg) 的**返回值**

**返回值：**

[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!NOTE]
>
> - 处于安全考虑，部分PowerWriter® 配置不允许更改(修改无效)，如：**m_targetName、m_limitOfNumberEnable、m_limitOfNumber**
> - 烧录器配置信息，默认PowerWriter® 启动时加载离线项目的信息，如果没有预载离线项目, 则返回的是默认值。

#### 1.4.1.4 设置AT 接口波特率{#ATCmdSetBaudrate}

ATCmdSetBaudrate

**调用参数**：S_ATCmdSetBaudrate

```c
typedef struct S_ATCmdObject
{
    union powerwriter_at_type
    {
        uint32_t m_baudrate;    // Set UART AT new baudrate;
    }property;
}S_ATCmdSetBaudrate;
```

m_baudrate: 设置新的波特率

**返回值：**

[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!WARNING]
>
> - USB 端口无需更改波特率，为CDC 接口，支持所有的波特率，自动设置，UART 端口AT 为硬件UART 端口，**默认波特率为 9600**。
> - PowerWriter® 在接收到指令之后，按照设置以前的波特率返回响应，如果设置成功，PowerWriter® 将自动进入新的波特率通信，如果失败，仍保持旧波特率设置。

### 1.4.2 在线操作指令{#OnlineAPI}：

> [!NOTE]
>
> 在线操作指令，需要先加载离线项目，进行数据预设才支持。

#### 1.4.2.1 连接目标芯片{#ATCmdConnectTarget}

ATCmdConnectTarget

**调用参数**：S_ATCmdObject

**返回值：**

[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

#### 1.4.2.2 获取目标芯片连接状态{#ATCmdGetTargetStatus}

ATCmdGetTargetStatus

**调用参数**：S_ATCmdObject

**返回值：**

[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

#### 1.4.2.3 获取目标芯片ID{#ATCmdGetTargetChipID}

ATCmdGetTargetChipID

**调用参数**：S_ATCmdObject

**返回值：**

[ATCmdRspTargetChipID](#ATCmdRspTargetChipID)、[ATCmdStatusError](#ATCmdStatusError)。

#### 1.4.2.4 返回目标芯片ID{#ATCmdRspTargetChipID}

ATCmdRspTargetChipID

**调用参数**：[ATCmdGetTargetChipID](#ATCmdGetTargetChipID)

**返回值：**

```c
    typedef struct S_ATCmdRspTargetChipID
    {
        uint8_t m_CIDSize;                   // Target chip ID size
        uint8_t m_CIDData[PW_TARGET_ID_MAX]; // Target chip ID data
    } S_ATCmdRspTargetChipID;
```

m_CIDSize：当前芯片的ID 长度

m_CIDData：当前芯片的ID Data Buffer ,预留缓冲区长度为 PW_TARGET_ID_MAX(16)

> [!NOTE]
>
> 部分芯片的ID是非连续存储的, PowerWriter® 会将非连续存储的芯片已连续存储的模式给出，去除冗余信息

#### 1.4.2.5 读取目标芯片数据{#ATCmdReadTargetMemory}

ATCmdReadTargetMemory

**调用参数**：S_ATCmdReadTargetMemory

```c
    typedef struct S_ATCmdReadTargetMemory{
        uint32_t   m_address;           //Target chip address, support such as SRAM、Flash、EEPROM、OTP etc...
        uint32_t   m_size;              //Data size of a single read (Must be less than 256)
    }S_ATCmdReadTargetMemory;
```

m_address：读取数据的地址，支持SRAM，外设寄存器值(**部分模块可能需要特殊权限，请跟我们反馈**)，Flash，EEPROM，OTP等。

m_size：读取数据的大小。

> [!CAUTION]
>
> 单次读取的大小不要超过 PW_BUFFER_MAX(256)，否则 PowerWriter® 只返回 PW_BUFFER_MAX 的长度。接口不提供连续读取指令，也不提供 mem8、mem16、mem32 接口；连续读取会提高吞吐，但需要较大的接收缓冲，对 UART 端的 AT 接口不友好。

**返回值：**参见[ATCmdRspTargetMemory](#ATCmdRspTargetMemory)、[ATCmdStatusError](#ATCmdStatusError)。

#### 1.4.2.6 返回目标芯片数据{#ATCmdRspTargetMemory}

ATCmdRspTargetMemory

**调用参数**：[ATCmdReadTargetMemory](#ATCmdReadTargetMemory)

**返回值：**S_ATCmdReadTargetMemory

```c
	// Respone target chip memory
    typedef struct S_ATCmdRspTargetMemory{
        uint32_t   m_address;               //Current data address
        uint32_t   m_size;                  //Current data size
        uint8_t    m_buffer[PW_BUFFER_MAX]; //Current data buffer (fixed length)
    }S_ATCmdRspTargetMemory;
```

m_address: 实际返回的数据的起始地址

m_size：实际成功读取到的数据长度

m_buffer：数据缓冲区 (**注：缓冲区为固定长度**)

#### 1.4.2.7 擦除目标芯片{#ATCmdEraseTarget}

ATCmdEraseTarget

**调用参数**：[S_ATCmdObject](#S_ATCmdObject)

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!NOTE]
>
> 擦除目标芯片的时间不确定，在执行此命令时，需要预留足够的等待时间。

#### 1.4.2.8 擦除目标芯片扇区{#ATCmdEraseTargetSectors}

ATCmdEraseTargetSectors

**调用参数**：ATCmdEraseTargetSectors

```c
    // Erase target chip
    typedef struct S_ATCmdReadTargetMemory{
        uint32_t   m_address;           //Target chip address, support such as SRAM、Flash、EEPROM、OTP etc...
        uint32_t   m_size;              //Data size of a single read (Must be less than 256)
    }S_ATCmdReadTargetMemory,
    S_ATCmdEraseTargetSectors;
```

m_address: 擦除目标芯片的地址（可以擦除Flash，EEPROM等带扇区表的存储空间）

m_size：擦除长度

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!CAUTION]
>
> 擦除的地址对齐到扇区起始地址，擦除整数个扇区是最优解，如果起始地址或者结束地址不对齐，**将会多擦除起始地址扇区(向下取整)，以及多擦除尾部一个扇区（向上取整）。**
>
> 擦除目标芯片的时间不确定，在执行此命令时，需要预留足够的等待时间。

#### 1.4.2.9 写入目标芯片数据{#ATCmdWriteTargetMemory}

ATCmdWriteTargetMemory

**调用参数**：S_ATCmdWriteTargetMemory

```c
    // Respone target chip memory
    // Write target chip memory
    typedef struct S_ATCmdTargetMemory{
        uint32_t   m_address;               //Current data address
        uint32_t   m_size;                  //Current data size
        uint8_t    m_buffer[PW_BUFFER_MAX]; //Current data buffer (fixed length)
    }S_ATCmdRspTargetMemory,
    S_ATCmdWriteTargetMemory;
```

m_address: 实际写入的数据的起始地址

m_size：实际写入读取的数据长度

m_buffer：数据缓冲区 (**注：缓冲区为固定长度**)

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!NOTE]
>
> 写入数据支持 SRAM、Flash、EEPROM、OTP 等区域；请仅写入文档支持的地址范围。

#### 1.4.2.10 读取目标芯片选项字{#ATCmdReadTargetOptionByte}

ATCmdReadTargetOptionByte

**调用参数**：S_ATCmdReadTargetOptionByte

**返回值：**[ATCmdRspTargetOptionByte](#ATCmdRspTargetOptionByte)、[ATCmdStatusError](#ATCmdStatusError)。

#### 1.4.2.11 返回目标芯片选项字{#ATCmdRspTargetOptionByte}

ATCmdRspTargetOptionByte

**调用参数**：[ATCmdReadTargetOptionByte](#ATCmdReadTargetOptionByte)

**返回值：**

```c
        // Respone target chip option byte
    typedef struct S_ATCmdRspTargetOptionByte{
        uint32_t    m_OBsize;                   //Option byte size
        uint8_t     m_OBData[PW_OB_MAX];        //Option byte data buffer
    }S_ATCmdRspTargetOptionByte;
```

m_OBsize：选项字节的长度

m_OBData：选项字节缓冲区（固定长度）

#### 1.4.2.12 写入目标芯片默认选项字{#ATCmdWriteTargetVendorOptionByte}

ATCmdWriteTargetVendorOptionByte

**调用参数**：S_ATCmdWriteTargetVendorOptionByte

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!CAUTION]
>
> 写入选项字，数据来源于离线项目 (pkg)中数据，必须确保先预载

#### 1.4.2.13 写入目标芯片用户选项字{#ATCmdWriteTargetUserOptionByte}

ATCmdWriteTargetUserOptionByte

**调用参数**：S_ATCmdWriteTargetUserOptionByte

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!CAUTION]
>
> 写入选项字，数据来源于离线项目(pkg)中数据，必须确保先预载

#### 1.4.2.14 复位目标芯片{#ATCmdTargetReset}

ATCmdTargetReset

**调用参数**：S_ATCmdTargetReset

```c
// Reset Target type
typedef enum E_resetType
{
    HWKeepLow,				//Hardware Keeplow
    HWNoneReset,			//Hardware high resistance state
    HWReset,				//Hardware reset
    HWCoreReset,			//Hardware & core reset
    CoreReset,				//Soft Core Reset
    VectorReset,			//Soft Vector Reset
    POROnly,				//Power On Reset
    PORAndRelease,			//Power On Reset and release port

    _TARGET_RESET_ = PW_ENUM_MAX
}E_resetType;

typedef struct S_ATCmdObject
{
    union powerwriter_at_type
    {
        uint32_t resetType;    // Set UART AT new baudrate;
    }property;
}S_ATCmdTargetReset;
```

resetType:  复位目标芯片操作类型。

**返回值：**

[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!CAUTION]
>
> 复位后，芯片会离线，如需再次执行在线操作，需要重新连接芯片，见连接芯片操作指令。

### 1.4.3 离线操作指令{#Offline}：

#### 1.4.3.1 查询离线项目信息{#ATCmdGetProjectInfo}

ATCmdGetProjectInfo

**调用参数**：S_ATCmdGetProjectInfo

**返回值：**新版固件返回 [ATCmdRspBlobObjectData](#ATCmdRspBlobObjectData)（207）分片流，
旧版固件兼容返回 [ATCmdRspProjectInfo](#ATCmdRspProjectInfo)（201），
错误时返回 [ATCmdStatusError](#ATCmdStatusError)。

主机发送 `ATCmdGetProjectInfo`（200）后：

1. 如果设备返回 `ATCmdRspProjectInfo`（201），按旧版 9 字节结构解析，仅前三个字段有效，
   其余扩展字段为空/0；
2. 如果设备返回 `ATCmdRspBlobObjectData`（207），按 `totalSize`、`sendedSize`、`packSize`
   循环继续发送 200 请求，直到累计接收字节数达到 `totalSize`，然后按
   `S_ATCmdRspProjectInfoObject` 序列化布局解析；
3. 收齐后如果再次发送 200，设备会从头重新发送该对象。

每次 200 请求的主机默认等待超时为 **15000 ms**（最大值；首次设备端构建工程信息可能耗时较长，
若设备立即返回 201 或 207，主机会在收到帧后立即继续，不会等满 15 秒）。
`ATCmdRspBlobObjectData`（207）与 `ATCmdSwitchOfflineProject`（207）数值相同但方向不同：
主机→设备的 207 是切换工程请求，设备→主机的 207 是分片响应。

#### 1.4.3.2 返回离线项目信息（旧版 201）{#ATCmdRspProjectInfo}

ATCmdRspProjectInfo

**调用参数**：[ATCmdGetProjectInfo](#ATCmdGetProjectInfo)

**返回值：**S_ATCmdRspProjectInfo（固定 9 字节，按 1 字节对齐、小端序）。

```C
// Response offline project information (legacy)
	typedef struct S_ATCmdRspProjectInfo{
		uint8_t		m_activate;			// 0 : Inactivate 1: Activate
		uint32_t	m_projectSize;		// Offline project size
		uint32_t	m_projectCrc32;		// Offline project crc32
	}S_ATCmdRspProjectInfo;
```

m_activate： 0 表示无效，1 表示有效

m_projectSize ： 离线项目的大小

m_projectCrc32 ： 离线项目的CRC32 校验值

旧版响应仅包含以上三个属性；主机返回的扩展对象中其余字段清零，工程名和固件列表为空。

#### 1.4.3.2.1 通用对象分片响应 `ATCmdRspBlobObjectData`（207）{#ATCmdRspBlobObjectData}

新版固件通过 `ATCmdRspBlobObjectData` 返回动态长度的 `S_ATCmdRspProjectInfoObject` 对象：

```C
typedef struct S_ATCmdRspBlobObjectData
{
    uint32_t totalSize;                  // Total serialized object size in bytes
    uint32_t sendedSize;                 // Cumulative bytes sent, including this chunk
    uint32_t packSize;                   // Valid bytes in packData, 1..PW_PACKAGE_SIZE (256)
    uint8_t  packData[PW_PACKAGE_SIZE];  // Current chunk data
} S_ATCmdRspBlobObjectData;
```

- `m_cmdSize` 推荐为 `12 + packSize`，主机也兼容固定发送整个结构体（`m_cmdSize = 268`）；
- `totalSize` 所有分片一致，最小 28 字节；主机**不限制固件数量和对象总大小**，按 `totalSize` 动态分配缓存；
- `sendedSize` 为已发送累计字节数（包含当前包），必须严格等于上一包累计值 + `packSize`；
- `packSize` 为 `1..256`；`packData` 前 `packSize` 字节有效；
- 开启 AES128-CBC 时，`m_cmdSize` 仍表示真实属性长度，不得包含 16 字节对齐填充；
- 动态内存申请失败时主机返回 `ATErrorStorageLess`（0xFFFB）。

对象序列化布局（所有整数小端、按 1 字节对齐、无 padding）：

| 偏移 | 长度 | 字段 | 类型 | 说明 |
| --- | --- | --- | --- | --- |
| 0 | 1 | `m_activate` | uint8 | 0 无效，1 有效 |
| 1 | 1 | `m_disableReadable` | uint8 | 0 工程文件不可回读；1 可回读（不含工程密码） |
| 2 | 2 | `m_projectNameLength` | uint16 | 工程名长度，含末尾 `\0`，范围 1..65535（uint16 字段宽度） |
| 4 | 4 | `m_projectSize` | uint32 | 离线工程大小 |
| 8 | 4 | `m_projectCrc32` | uint32 | 离线工程 CRC32 |
| 12 | 4 | `m_option_byte_checksum` | uint32 | 选项字节 checksum 或 CRC32 |
| 16 | 4 | `m_firmwares_count` | uint32 | 用户固件数量，0..N（主机不设固定上限） |
| 20 | 8 | `m_totalchecksum` | uint64 | 所有固件 checksum 累计值 |
| 28 | `m_projectNameLength` | `m_projectName` | char[] | 工程名，NUL 结尾，PWX1 用 UTF-8，其它设备用多字节编码 |
| 随后 | `24 + nameLen` × `firmwares_count` | 固件记录 | 可变 | 每条固定头后紧跟固件名 |

每个固件记录固定 24 字节头部，随后是 `m_firmwareNameLength` 字节固件名：

| 相对偏移 | 长度 | 字段 | 类型 | 说明 |
| --- | --- | --- | --- | --- |
| 0 | 4 | `flashAddr` | uint32 | 固件在目标芯片中的起始地址 |
| 4 | 4 | `flashSize` | uint32 | 固件大小 |
| 8 | 4 | `m_origin_data_crc32` | uint32 | 固件原始数据 CRC32 |
| 12 | 8 | `m_origin_data_checksum` | uint64 | 固件原始数据 checksum |
| 20 | 4 | `m_firmwareNameLength` | uint32 | 固件名长度，含末尾 `\0`，范围 1..N（受总大小约束） |
| 24 | `m_firmwareNameLength` | `m_firmwareName` | char[] | 固件名，NUL 结尾，编码规则同工程名 |

总长度公式：`28 + m_projectNameLength + Σ(24 + m_firmwareNameLength_i)`。
主机自动识别名字编码：先按严格 UTF-8 解码，失败则按 GB18030（兼容 GBK/GB2312）解码。
字段 `m_disableReadable`、序列化细节与设备端实现要求详见固件开发文档 `PROJECT_INFO_DEVICE.md`。

#### 1.4.3.3 加载离线项目{#ATCmdLoadProject}

ATCmdLoadProject

**调用参数**：S_ATCmdLoadProject

```c
//Load offline project to PowerWriter
	typedef struct S_ATCmdLoadProject
	{
		uint8_t			m_password[PW_PROJECT_PWD_SIZE]		//Project password 
		uint32_t		m_projectSize;						//Project Size
		uint32_t		m_projectCRC32;						//Project crc32
        char			m_name[PW_MAX_NAME_SIZE];			//Prohect name
	}S_ATCmdLoadProject;
```

m_password: 项目文件密码

m_projectSize：项目文件大小

m_projectCRC32：项目文件的CRC32 校验值

m_name: 项目名称

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!IMPORTANT]
>
> - 项目文件密码最长为16个字符，如果**密码短于16 字节，剩余的部分请用 0x00 填充**。
> - 项目文件密码传输是敏感数据，对安全有需求的用户，请开启 AT 通讯加密功能（**加密算法为 AES128 CBC**）。

#### 1.4.3.4 加载离线项目发送{#ATCmdLoadProjectSend}

ATCmdLoadProjectSend

**调用参数**：S_ATCmdLoadProjectSend

```c
//Load offline project to PowerWriter send
	typedef struct S_ATCmdLoadProjectSend
	{
		uint32_t		m_offset;							//offset of project
		uint32_t		m_Size;								//currrent acitvate 
		uint8_t			m_data[PW_PACKAGE_SIZE];			//data buffer
	}S_ATCmdLoadProjectSend;
```

m_offset：当前发送数据的偏移地址。

m_Size：当前发送的长度。

m_data：当前数据缓冲区。

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

#### 1.4.3.5 禁用离线项目{#ATCmdDisableProject}

ATCmdDisableProject:

**调用参数**：S_ATCmdDisableProject

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

#### 1.4.3.6 启动离线烧录{#ATCmdStartOffline}

ATCmdStartOffline:

**调用参数**：S_ATCmdStartOffline

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

#### 1.4.3.7 查询离线状态{#ATCmdGetOfflineStatus}

ATCmdGetOfflineStatus

**调用参数**：S_ATCmdGetOfflineStatus

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)、[ATCmdStatusProgress](#ATCmdStatusProgress)。

#### 1.4.3.8 切换离线项目{#ATCmdSwitchOfflineProject}

ATCmdSwitchOfflineProject

**调用参数**：S_ATCmdSwitchOfflineProject

```c
	// Mode when switching projects
	typedef enum S_SwitchPrjReloadType
	{
		SWITCH_PROJECT_TYPE_RESUME = 0, /* Resume previous project progress */
		SWITCH_PROJECT_TYPE_RELOAD,		/* Reload project */

		SWITCH_PROJECT_TYPE_MAX = PW_ENUM_MAX
	} S_SwitchPrjReloadType;

	typedef struct S_ATCmdSwitchOfflineProject
	{
		S_SwitchPrjReloadType m_reloadType;		 // Reload type
		uint8_t m_password[PW_PROJECT_PWD_SIZE]; // Project password
		char m_name[PW_MAX_FILE_NAME];			 // Project name
	} S_ATCmdSwitchOfflineProject;
```

m_reloadType: 项目切换模式，恢复之前的状态或者重新开始

m_password：项目文件密码，加载已经烧录过的项目时，密码为非必须

m_name：项目文件的名称或者路径

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!NOTE]
>
> 本命令只有PWX1 设备受支持。

### 1.4.4 测试与生产{#factory}

#### 1.4.4.1：运行测试SRAM 固件{#ATCmdFactoryRunSRAMFW}

ATCmdFactoryRunSRAMFW

**调用参数**：S_ATCmdFactoryRunSRAMFW

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

#### 1.4.4.2：运行测试Flash 固件{#ATCmdFactoryRunFlashFW}

ATCmdFactoryRunFlashFW

**调用参数**：S_ATCmdFactoryRunFlashFW

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

### 1.4.5 扩展指令{#extend}

#### 1.4.5.1 广播 {#ATCmdBroadcast}

ATCmdBroadcast

**调用参数**：S_ATCmdBroadcast

```c
typedef enum S_ATCmdBroadcastDirection{
		DIR_CDC2UART,										//Forwarding from USB to UART
		DIR_UART2CDC,										//Forwarding from UART to USB
		
		_DIR_MAX_ = UINT32_MAX
	}S_ATCmdBroadcastDirection;
	
	typedef struct S_ATCmdBroadcast
	{
        uint8_t					m_keepATFrame;				//0 : Forwarding valid data, 1: forwarding Full AT frame data
		S_ATCmdBroadcastDirection	m_dirType;				//Direction
		uint32_t				m_size;						//Activate size
		uint8_t					m_data[PW_PACKAGE_SIZE]		//data
	}S_ATCmdBroadcast;
```

m_keepATFrame：0表示只转发有效数据，1 表示转发完整的AT 帧结构（**在其他系统上也需要解析AT 指令**）

m_dirType：广播的方向。

m_size：当前发送数据的长度

m_data：数据缓冲区

**返回值：**[ATCmdStatusOK](#ATCmdStatusOK)、[ATCmdStatusError](#ATCmdStatusError)。

> [!IMPORTANT]
>
> 为何要指定传输路径：部分产品上只有USB 和 UART 两个端口，但是其他产品上可能有多个转发端口，这是为了兼容考虑。

#### 1.4.5.2 I2C 透传 {#ATCmdI2cTransfer}

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

`ATCmdI2cTransfer = 501`（请求）与 `ATCmdRspI2cTransfer = 502`（响应）用于把一次标准 I2C 事务
（7/10 位地址、0..4 字节访问地址前缀、最多 256 字节写、最多 256 字节读、Repeated START 或 STOP+START）
透传到设备侧 I2C 总线。未实现该扩展的设备可能返回 `ATCmdStatusError`（`ATErrorCmd = 43`），主机将其识别为
不支持。主机侧调用见
[CLI 参考](CLI_REFERENCE.md) 与 [集成指南](INTEGRATION.md)。

**调用参数**：`S_ATCmdI2cTransfer`（变长属性，请求头 9 个 uint32 共 36 字节，`m_cmdSize = 36 + m_writeLength`，
范围 36..292，结构体固定 292 字节，小端，打包；字段偏移：flags 0、slave 4、accessAddressLength 8、accessAddress 12、
writeLength 16、readLength 20、clockKhz 24、timeoutMs 28、index 32、writeData 36）：

```c
/* Flags for S_ATCmdI2cTransfer::m_flags */
typedef enum E_ATI2cTransferFlag
{
    ATI2cFlagNone = 0,
    ATI2cFlagTenBitAddress = (1u << 0), /* m_slaveAddress is a 10-bit address (0x000..0x3FF) */
    ATI2cFlagRepeatedStart = (1u << 1), /* Read phase uses Repeated START instead of STOP + START */
    _ATI2cFlagMax = PW_ENUM_MAX
} E_ATI2cTransferFlag;

typedef struct S_ATCmdI2cTransfer
{
    uint32_t m_flags;              /* E_ATI2cTransferFlag bit mask */
    uint32_t m_slaveAddress;       /* Unshifted 7-bit (0x00..0x7F) or 10-bit (0x000..0x3FF) address */
    uint32_t m_accessAddressLength;     /* Access-address prefix byte count, 0..4 */
    uint32_t m_accessAddress;    /* Access-address prefix value, low accessAddressLength bytes sent MSB first */
    uint32_t m_writeLength;        /* Valid bytes in m_writeData, 0..256 */
    uint32_t m_readLength;         /* Bytes to read, 0..256 */
    uint32_t m_clockKhz;           /* Requested SCL in kHz, 0 = default 100 kHz, max 3400 */
    uint32_t m_timeoutMs;          /* Device bus timeout in ms, 0 = default 1000 ms, max 60000 */
    uint32_t m_index;              /* Device-side auxiliary index 0..0xFFFFFFFF, default 0; never sent to the I2C slave */
    uint8_t  m_writeData[256];     /* Write-phase data bytes (only first m_writeLength in frame) */
} S_ATCmdI2cTransfer;              /* sizeof = 292 */
```

请求帧长度上限：最大写数据 256 时 `cmdSize = 292`，未加密 `frameLength = 312`，AES 加密 `frameLength = 316`
（载荷 300→对齐 304）；响应帧仍为 `cmdSize = 268`、未加密 288 / 加密 300。

字段语义与边界：

- `m_slaveAddress` 为**未左移**的从机地址；7 位范围 0x00..0x7F，10 位范围 0x000..0x3FF（需置 `ATI2cFlagTenBitAddress`）。
- `m_accessAddressLength` 为 0..4；`m_accessAddress` 的低 `m_accessAddressLength` 字节按**高位在前**发送
  （例如长度 2、值 0x1234 发送 `0x12, 0x34`）；长度为 0 时不发送访问地址前缀并忽略该字段，
  长度 1..3 时值不得超出该长度可表示范围。
- `m_writeLength` / `m_readLength` 为 0..256；写阶段在总线上最多 4 + 256 = 260 字节（单页，不自动分包）。
  帧属性长度只包含 `m_writeLength` 个写数据字节（`m_cmdSize = 36 + m_writeLength`）。
- `m_clockKhz` 为 0 时使用默认 100 kHz，最大 3400 kHz；`m_timeoutMs` 为 0 时使用默认 1000 ms，最大 60000 ms。
- `m_index` 为设备侧辅助索引（uint32，完整范围 0..0xFFFFFFFF，默认 0）：只传给 PowerWriter 设备固件，
  **绝不发送到 I2C 从机**，也不进入地址、访问地址前缀、写/读数据或总线字节流。对协议/主机而言它是不透明参数：
  多通道（一对多）烧录器可将其作为通道索引，其它固件可用于自身用途或直接接受并忽略。设备在协议层必须接受
  任意 uint32；若固件需要特定 index 取值，可在接触总线前按自身策略返回 `ATI2cStatusInvalidParameter`（1）或
  `ATI2cStatusNotSupported`（8），否则忽略。主机 C API/bridge 参数类型为 uint32_t（天然覆盖 0..0xFFFFFFFF），
  Python 客户端与 CLI/GUI 显式校验该范围（CLI 越界提示 `I2C index must be 0..0xFFFFFFFF`）。
  502 响应固定 268 字节，不包含也不回显 index。
- `ATI2cFlagRepeatedStart` 只在写阶段与读阶段同时存在时生效；对直接读（无写阶段）与只写事务忽略。
- 未定义标志位、越界字段等非法请求由设备返回 `ATI2cStatusInvalidParameter`（1），且不发起总线时序。
- 事务顺序：START + 地址(W) + [访问地址前缀] + [写数据]；若 `m_readLength > 0`，则按标志位发
  Repeated START 或 STOP + 新 START，接着 地址(R) + 读 `m_readLength` 字节 + STOP；否则直接 STOP。
  无访问地址前缀、无写数据且 `m_readLength == 0` 时为地址探测（START + 地址(W) + STOP）。
  仅有访问地址前缀、`m_writeLength == 0` 时为仅写访问地址前缀操作。

**命令返回**：`S_ATCmdRspI2cTransfer`（固定 268 字节属性，`m_cmdSize = 268`）：

```c
typedef struct S_ATCmdRspI2cTransfer
{
    uint32_t m_status;          /* E_ATI2cStatus wire value */
    uint32_t m_writeLength;     /* Acknowledged m_writeData bytes (access-address prefix excluded) */
    uint32_t m_readLength;      /* Valid bytes in m_readData */
    uint8_t  m_readData[256];   /* Read data; bytes at index >= m_readLength must be zero */
} S_ATCmdRspI2cTransfer;        /* sizeof = 268 */
```

- `m_status == 0`（OK）时：`m_writeLength` 等于请求 `m_writeLength`，`m_readLength` 等于请求 `m_readLength`；
- 失败时：`m_writeLength` 为出错前完整被 ACK 的写数据字节数（不含访问地址前缀），`m_readLength` 为
  已完整读到的字节数（0..请求值），尾部 `m_readData` 必须清零；只写请求的 `m_readLength` 恒为 0；
- 对格式合法的 501 请求，设备**始终**以 502 响应（包括总线错误），不使用 `ATCmdStatusError` 表示总线错误。

状态码 `E_ATI2cStatus`（`m_status` 线值）：

| 数值 | 枚举名 | 含义 |
| --- | --- | --- |
| 0 | `ATI2cStatusOk` | 传输完整成功 |
| 1 | `ATI2cStatusInvalidParameter` | 请求字段越界或不一致（设备不接触总线）；或固件按自身策略拒绝该 `m_index` 取值 |
| 2 | `ATI2cStatusAddressNack` | 从机未应答地址（写/读地址、10 位地址字节） |
| 3 | `ATI2cStatusAccessNack` | 从机未应答访问地址前缀字节 |
| 4 | `ATI2cStatusDataNack` | 从机未应答写数据字节 |
| 5 | `ATI2cStatusTimeout` | 总线/时钟拉伸/等待超时 |
| 6 | `ATI2cStatusBusError` | 总线错误（如误 START/STOP） |
| 7 | `ATI2cStatusArbitrationLost` | 多主机仲裁丢失 |
| 8 | `ATI2cStatusNotSupported` | 透传未启用、请求的模式/时钟不支持，或固件按自身策略不接受该 `m_index` 取值 |
| 9 | `ATI2cStatusBusy` | I2C 外设或设备忙 |
| 10 | `ATI2cStatusTransportError` | 仅主机使用（无有效响应/畸形响应），设备不得返回 |
| 2147483647 | `ATI2cStatusUnknown` | 仅主机使用（未知状态值），设备不得返回 |

NACK 归类：地址阶段（写或读地址）ACK 失败 → `AddressNack`；前 `m_accessAddressLength` 个访问地址前缀字节中的
ACK 失败 → `AccessNack`；其后的写数据 ACK 失败 → `DataNack`。

主机 `E_ATCmdError` 的 I2C 扩展错误定义在独立扩展区间（`3000` 起，位于 16 位错误码空间的未占用段）：

| 数值 | 枚举名 | 含义 |
| --- | --- | --- |
| 3004 | `ATErrorI2cInvalidParameter` | I2C 请求参数越界或不一致 |
| 3005 | `ATErrorI2cAddressNack` | 从机未应答地址 |
| 3006 | `ATErrorI2cAccessNack` | 从机未应答访问地址前缀 |
| 3007 | `ATErrorI2cDataNack` | 从机未应答写数据 |
| 3008 | `ATErrorI2cBusError` | I2C 总线错误 |
| 3009 | `ATErrorI2cArbitrationLost` | I2C 仲裁丢失 |
| 3010 | `ATErrorI2cNotSupported` | I2C 透传或请求模式/时钟不支持 |

主机将设备 `m_status` 映射为 `ATI2cStatus` 输出与 `powerwriter_at_last_error()`：
0→`ATErrorNone(0)`、1→3004、2→3005、3→3006、4→3007、5→`ATErrorTimeout(13)`、6→3008、7→3009、8→3010、
9→`ATErrorBusy(3)`、10 或未知/畸形响应→`ATErrorPacket(39)`；本地校验失败→3004，长度超限→`ATErrorSize(37)`，
空指针→`ATErrorNullValue(44)`；设备不支持命令回复 `ATCmdStatusError(ATErrorCmd=43)` 时输出状态
`ATI2cStatusNotSupported` 并保留 `lastError = 43`。

#### 1.4.5.3 目标校验值读取（扩展命令） {#ATCmdReadTargetChecksum}

> [!WARNING]
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

`ATCmdReadTargetChecksum = 503`（请求）与 `ATCmdRspTargetChecksum = 504`（响应）用于读取目标芯片的
**4 字节校验值**，可指定设备侧操作超时与设备侧辅助/通道索引 `m_index`。未实现该扩展的设备可能返回
`ATCmdStatusError`（`ATErrorCmd = 43`），主机将其识别为不支持。主机侧调用见
[CLI 参考](CLI_REFERENCE.md) 与 [集成指南](INTEGRATION.md)。

**调用参数**：`S_ATCmdReadTargetChecksum`（固定 8 字节属性，`m_cmdSize = 8`，小端，打包）：

```c
typedef struct S_ATCmdReadTargetChecksum
{
    uint32_t m_timeoutMs; /* 设备侧操作超时（ms）；0 = 默认 3000 ms，最大 120000 ms */
    uint32_t m_index;     /* 设备侧辅助/通道索引 0..0xFFFFFFFF，默认 0；不发送到目标芯片 */
} S_ATCmdReadTargetChecksum; /* sizeof = 8 */
```

- `m_timeoutMs` 为 `0..120000`；0 表示默认 3000 ms。该超时覆盖设备侧（烧录器或目标芯片）读取/计算校验值的
  全过程；主机等待响应时间为 `5000 + 有效超时` ms（默认 8000 ms，最大 125000 ms）。
- `m_index` 为设备侧辅助索引（uint32，完整范围 0..0xFFFFFFFF，默认 0）：仅传给 PowerWriter 设备固件
  （例如多通道烧录器的通道索引），**绝不发送到目标芯片**，不改变校验值计算或响应布局；协议层接受任意
  uint32，固件可按自身策略在开始操作前返回 `InvalidParameter`（1）或 `NotSupported`（4）。
- 504 响应固定 8 字节，不包含也不回显 index。

请求/响应帧长：属性 `cmdSize = 8`，未加密 `frameLength = 28`，AES 加密时载荷 16 字节已对齐，`frameLength = 28`。

**命令返回**：`S_ATCmdRspTargetChecksum`（固定 8 字节属性，`m_cmdSize = 8`）：

```c
typedef struct S_ATCmdRspTargetChecksum
{
    uint32_t m_status;   /* E_ATTargetChecksumStatus 线值（设备返回 0..5） */
    uint32_t m_checksum; /* 4 字节校验值（小端 uint32）；仅 m_status == 0 时有效，失败必须写 0 */
} S_ATCmdRspTargetChecksum; /* sizeof = 8 */
```

- `m_status == 0`（OK）时 `m_checksum` 为 4 字节校验值；校验值本身可为 0；
- `m_status != 0` 时 `m_checksum` 必须为 0；
- 对格式合法的 503 请求，设备**始终**以 504 响应（包括超时/失败），不使用 `ATCmdStatusError` 表示校验失败；
- 旧固件未实现 503 时按未知命令返回 `ATCmdStatusError(ATErrorCmd=43)`，主机识别为不支持。

状态码 `E_ATTargetChecksumStatus`（`m_status` 线值）：

| 数值 | 枚举名 | 含义 |
| --- | --- | --- |
| 0 | `ATTargetChecksumStatusOk` | 校验值读取成功 |
| 1 | `ATTargetChecksumStatusInvalidParameter` | 请求参数非法（如 `m_timeoutMs > 120000`）或固件策略拒绝该 index |
| 2 | `ATTargetChecksumStatusTimeout` | 校验值读取/计算超时 |
| 3 | `ATTargetChecksumStatusBusy` | 资源忙，当前无法执行 |
| 4 | `ATTargetChecksumStatusNotSupported` | 扩展/目标芯片/请求模式不支持 |
| 5 | `ATTargetChecksumStatusFailed` | 目标未连接、读取或计算失败 |
| 6 | `ATTargetChecksumStatusTransportError` | 仅主机使用（无有效响应/畸形响应）；设备不得返回 |
| 2147483647 | `ATTargetChecksumStatusUnknown` | 仅主机使用（未知状态值）；设备不得返回 |

主机 `E_ATCmdError` 的目标校验值扩展错误定义在独立扩展区间（`3000` 起，位于 16 位错误码空间的未占用段）：

| 数值 | 枚举名 | 含义 |
| --- | --- | --- |
| 3011 | `ATErrorTargetChecksumInvalidParameter` | 目标校验值请求参数非法 |
| 3012 | `ATErrorTargetChecksumNotSupported` | 目标校验值扩展不支持 |
| 3013 | `ATErrorTargetChecksumFailed` | 目标校验值读取或计算失败 |

主机状态映射：`m_status` 0→OK/`ATErrorNone`、1→3011、2→`ATErrorTimeout(13)`、3→`ATErrorBusy(3)`、
4→3012、5→3013、6 或未知/畸形响应→`ATErrorPacket(39)`；旧固件 `ATCmdStatusError(ATErrorCmd=43)` 映射为
`NotSupported` 且保留 `lastError = 43`。

示例（未加密、小端）：

```text
请求 timeoutMs=3000,index=0:
  属性: B8 0B 00 00 00 00 00 00
  帧:   50 57 41 54 1C 00 00 00 F7 01 00 00 08 00 00 00 B8 0B 00 00 00 00 00 00 73 50 9C 0D 28
响应 status=0,checksum=0xA1B2C3D4:
  属性: 00 00 00 00 D4 C3 B2 A1
  帧:   50 57 41 54 1C 00 00 00 F8 01 00 00 08 00 00 00 00 00 00 00 D4 C3 B2 A1 32 F7 9F C9 28
响应 status=5(Failed),checksum=0:
  属性: 05 00 00 00 00 00 00 00
```

#### 1.4.5.4 目标动作（扩展命令） {#ATCmdTargetActions}

> [!WARNING]
> 目标动作为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

目标动作提供通用的板级基础动作，与 I2C 透传（501/502）、目标校验值读取（503/504）配合，可经 AT 接口
完成目标上电复位、进入测试模式、总线恢复、数据读写与校验等流程；不包含任何芯片相关寄存器序列。

| 动作 | 请求 | 响应 | 请求属性大小 |
| --- | --- | --- | --- |
| PowerOnReset | `ATCmdTargetPowerOnReset = 505` | `ATCmdRspTargetPowerOnReset = 506` | 8 字节 |
| EnterTestMode | `ATCmdTargetEnterTestMode = 507` | `ATCmdRspTargetEnterTestMode = 508` | 12 字节 |
| BusRecover | `ATCmdBusRecover = 509` | `ATCmdRspBusRecover = 510` | 16 字节 |

**PowerOnReset 请求**：`S_ATCmdTargetPowerOnReset`（固定 8 字节，小端，打包）：

```c
typedef struct S_ATCmdTargetPowerOnReset
{
    uint32_t m_timeoutMs; /* 设备侧动作超时（ms）；0 = 默认 3000 ms，最大 120000 ms */
    uint32_t m_index;     /* 设备侧辅助/通道索引 0..0xFFFFFFFF，默认 0；不发送到目标芯片 */
} S_ATCmdTargetPowerOnReset; /* sizeof = 8 */
```

**EnterTestMode 请求**：`S_ATCmdTargetEnterTestMode`（固定 12 字节）：

```c
typedef struct S_ATCmdTargetEnterTestMode
{
    uint32_t m_timeoutMs; /* 设备侧动作超时（ms）；0 = 默认 3000 ms，最大 120000 ms */
    uint32_t m_index;     /* 设备侧辅助/通道索引 0..0xFFFFFFFF，默认 0 */
    uint32_t m_mode;      /* 设备定义测试模式；0 = 固件默认测试模式 */
} S_ATCmdTargetEnterTestMode; /* sizeof = 12 */
```

**BusRecover 请求**：`S_ATCmdBusRecover`（固定 16 字节）：

```c
typedef struct S_ATCmdBusRecover
{
    uint32_t m_timeoutMs; /* 设备侧动作超时（ms）；0 = 默认 3000 ms，最大 120000 ms */
    uint32_t m_index;     /* 设备侧辅助/通道索引 0..0xFFFFFFFF，默认 0 */
    uint32_t m_bus;       /* 设备定义总线；0 = 默认 I2C 总线 */
    uint32_t m_sclPulses; /* SCL 脉冲数；0 = 默认 9；有效显式范围 1..255 */
} S_ATCmdBusRecover; /* sizeof = 16 */
```

**命令返回**：三个响应结构布局相同（固定 8 字节，`m_cmdSize = 8`）：

```c
typedef struct S_ATCmdRspTargetPowerOnReset
{
    uint32_t m_status;   /* E_ATTargetActionStatus 线值（设备返回 0..5） */
    uint32_t m_reserved; /* 保留；固件必须写 0，主机忽略 */
} S_ATCmdRspTargetPowerOnReset; /* sizeof = 8 */
/* S_ATCmdRspTargetEnterTestMode（508）、S_ATCmdRspBusRecover（510）布局相同 */
```

- 对格式合法的 505/507/509 请求，设备**始终**以对应响应 506/508/510 返回（包括超时/失败），
  不使用 `ATCmdStatusError` 表示动作失败；
- 旧固件未实现时按未知命令返回 `ATCmdStatusError(ATErrorCmd=43)`，主机识别为 `NotSupported`；
- 响应 `m_cmdSize` 恒为 8，不包含也不回显 index；
- `m_timeoutMs` 覆盖动作全过程，主机等待响应时间为 `5000 + 有效超时` ms（默认 8000 ms，最大 125000 ms）。

状态码 `E_ATTargetActionStatus`（`m_status` 线值）：

| 数值 | 枚举名 | 含义 |
| --- | --- | --- |
| 0 | `ATTargetActionStatusOk` | 动作完成 |
| 1 | `ATTargetActionStatusInvalidParameter` | 参数非法或固件策略拒绝 index |
| 2 | `ATTargetActionStatusTimeout` | 动作超时 |
| 3 | `ATTargetActionStatusBusy` | 资源忙 |
| 4 | `ATTargetActionStatusNotSupported` | 命令/模式/总线不支持 |
| 5 | `ATTargetActionStatusFailed` | 执行失败 |
| 6 | `ATTargetActionStatusTransportError` | 仅主机使用，设备不得返回 |
| 2147483647 | `ATTargetActionStatusUnknown` | 仅主机使用，设备不得返回 |

主机 `E_ATCmdError` 的目标动作扩展错误定义在独立扩展区间（`3000` 起，位于 16 位错误码空间的未占用段）：

| 数值 | 枚举名 | 含义 |
| --- | --- | --- |
| 3014 | `ATErrorTargetActionInvalidParameter` | 目标动作请求参数非法 |
| 3015 | `ATErrorTargetActionNotSupported` | 目标动作命令/模式/总线不支持 |
| 3016 | `ATErrorTargetActionFailed` | 目标动作执行失败 |

主机状态映射：`m_status` 0→OK/`ATErrorNone`、1→3014、2→`ATErrorTimeout(13)`、3→`ATErrorBusy(3)`、
4→3015、5→3016、6 或未知/畸形响应→`ATErrorPacket(39)`；旧固件 `ATCmdStatusError(ATErrorCmd=43)` 映射为
`NotSupported` 且保留 `lastError = 43`。

帧长：PowerOnReset 请求属性 8 字节，未加密/AES 加密 `frameLength` 均为 28；EnterTestMode 请求属性 12 字节，
未加密 32、AES 加密 44；BusRecover 请求属性 16 字节，未加密 36、AES 加密 44；响应均为 8 字节 / 28。

示例（未加密、小端）：

```text
PowerOnReset 请求 timeoutMs=3000,index=0:
  属性: B8 0B 00 00 00 00 00 00
  帧:   50 57 41 54 1C 00 00 00 F9 01 00 00 08 00 00 00 B8 0B 00 00 00 00 00 00 D8 A6 1E 2D
  成功响应 status=0,reserved=0（506）:
  属性: 00 00 00 00 00 00 00 00
  帧:   50 57 41 54 1C 00 00 00 FA 01 00 00 08 00 00 00 00 00 00 00 00 00 00 00 C2 8B C2 03

EnterTestMode 请求 timeoutMs=3000,index=0,mode=0:
  属性: B8 0B 00 00 00 00 00 00 00 00 00 00
  帧:   50 57 41 54 20 00 00 00 FB 01 00 00 0C 00 00 00 B8 0B 00 00 00 00 00 00 00 00 00 00 BF 15 86 AA

BusRecover 请求 timeoutMs=3000,index=0,bus=0,sclPulses=9:
  属性: B8 0B 00 00 00 00 00 00 00 00 00 00 09 00 00 00
  帧:   50 57 41 54 24 00 00 00 FD 01 00 00 10 00 00 00 B8 0B 00 00 00 00 00 00 00 00 00 00 09 00 00 00 10 EA 70 DD
```

### 1.4.6 调试指令{#debug}

本接口不包含该组指令。

### 1.4.7 IO控制指令{#IO}

本接口不包含该组指令。

### 1.4.8 状态{#S_ATCmdObject}

#### 1.4.8.1 返回Status Ok{#ATCmdStatusOK}

**调用参数**：主流无数据返回的命令，都返回Ok 响应。

**返回**：S_ATCmdObject

#### 1.4.8.2 返回Status Error{#ATCmdStatusError}

**调用参数**：**所有命令都有可能返回** ATCmdStatusError，不再详细描述。

**返回**：

```c
typedef struct S_ATCmdObject
{
	union powerwriter_at_type
    {
        uint32_t m_errorcode;   // Status error code
    }property;
} S_ATCmdStatusError;
```

**m_errorcode**: 返回的错误码，具体请查看 powerwriter_at_error.h 中的定义

#### 1.4.8.3 返回Status Progress{#ATCmdStatusProgress}

**调用参数**：[ATCmdGetOfflineStatus](#ATCmdGetOfflineStatus)。

**返回**：

```c
//ATCmdStatusProgress
typedef struct S_ATCmdStatusProgress{
    uint32_t    m_total;          //Total size
    uint32_t    m_processed;      //Processed size
}S_ATCmdStatusProgress;
```

m_total：处理总长度

m_processed：已处理的长度

## 1.5 测试说明

Windows、Linux、macOS 三平台的原生 CLI 与 C# CLI 均通过同一套设备模拟器对拍；
测试范围与命令见 [测试指南](TESTING.md)。
