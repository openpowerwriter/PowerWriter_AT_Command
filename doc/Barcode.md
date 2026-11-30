# powerwriter at core barcode 扫码枪支持

# 1：命令码

```c
	// PowerWriter AT command type
	typedef enum E_ATCmdType
	{
		ATCmdStartOfflineWithBarcode = 208, 

		// Align to 4 bytes, compiler independent
		_ATCmdTypeMax = PW_ENUM_MAX
	} E_ATCmdType;
```

ATCmdStartOfflineWithBarcode 和 ATCmdStartOffline 命令类似，也是用于启动离线烧录动作，不过，相对于离线烧录，可以携带更多的参数和模式，提供更丰富的灵活性，整体功能类似于扫码枪插件，详见，用户手册：[5.4 扫码枪 | PowerWriter文档中心](https://docs.powerwriter.com/docs/next/pwx1/applicationnote/barcodescanner)，以及开发手册：E:\CloudDisk\开发规范\PowerWriter 扫码枪开发规范.md。

# 2：命令payload

```c
	
	// Barcode string buffer size, including the terminating NUL.
	// 2332 = 2331 data bytes (QR Code version 40, byte mode, ECC level M) + NUL.
	#define BARCODE_MAX_STRING_SIZE		(2332)

	/* user defined barcode value type */
	typedef enum E_BarcodeValueType 
	{
		BarcodeStringLittle = 0,			/* string type (little endian) */
		BarcodeStringBig,					/* string type (big endian) */
		BarcodeBCD8421CompressedLittle,		/* 8421 BCD compressed type (little endian)  */
		BarcodeBCD8421CompressedBig,		/* 8421 BCD compressed type (big endian)  */
		BarcodeBCD8421UncompressedLittle,	/* 8421 BCD uncompressed type (little endian)  */
		BarcodeBCD8421UncompressedBig,		/* 8421 BCD uncompressed type (big endian)  */
		BarcodeDecimalLittle,				/* decimal type (little endian)  */
		BarcodeDecimalBig,					/* decimal type (big endian)  */
		BarcodeHexadecimalLittle,			/* hexadecimal type (little endian)  */
		BarcodeHexadecimalBig,				/* hexadecimal type (big endian)  */
		Barcode4charBig,					/* four byte char string */

		BarcodeMaxType = UINT32_MAX
	}E_BarcodeValueType;

	#pragma pack(push, 1)

	/* user defined barcode align type */
	typedef struct S_BarcodeAlignType
	{
		bool			m_enable;			/* Enable align */
		uint16_t		m_align_to_bytes;	/* 0~1 : keep origin size */
		uint8_t			m_padding_byte;		/* padding byte when not aligned */
	}S_BarcodeAlignType;

	/* user defined barcode program type */
	typedef enum E_BarcodeProgramType
	{
		BarcodeProgramOnly = 0,				/* programming barcode only */
		BarcodeProgramWithOffline,			/* program barcode data during offline programming */

		BarcodeProgramMaxType = UINT32_MAX
	}E_BarcodeProgramType;

	/* user defined barcode scanner data */
	typedef struct S_ATCmdStartOfflineWithBarcode
	{
		E_BarcodeValueType			m_barcode_type;		/* Barcode type */
		S_BarcodeAlignType			m_align_type;		/* align type */
		E_BarcodeProgramType		m_program_type;		/* program type */
		uint32_t					m_write_address;	/* write address */
		char						m_barcode_string[BARCODE_MAX_STRING_SIZE];	/* barcode string, max 2331 data bytes + NUL */
        
	}S_ATCmdStartOfflineWithBarcode;

	#pragma pack(pop)

	// Packed 1-byte layout (multi-byte fields are little-endian):
	//   offset 0:  m_barcode_type (4 bytes)
	//   offset 4:  m_align_type (4 bytes)
	//   offset 8:  m_program_type (4 bytes)
	//   offset 12: m_write_address (4 bytes)
	//   offset 16: m_barcode_string (2332 bytes: max 2331 data bytes + NUL)
	//   sizeof(S_ATCmdStartOfflineWithBarcode) = 2348 (max buffer; wire m_cmdSize is variable)
```

扫码枪在at core 中的支持，主要以数据码为主，并且本身不需要支持动作码，动作码可以直接通过调用api 实现，此外，码的识别动作，裁剪配置，由调用方的应用打码提供，所以，在烧录器端，只需要处理接收到的码以何种方式写入到芯片的什么地方，就可以实现最终的操作，根据以上的结论，对扫码枪的结构进行了精简，只保留数据码写入动作。

> 说明：`BARCODE_MAX_STRING_SIZE` 是 AT 命令的字符串缓冲区大小，包含结尾的 NUL；实际最大数据为 2331 字节（QR Code Version 40、Byte 模式、ECC M 级）。《PowerWriter 扫码枪开发规范》中的 2331 指最大数据字符数，对应本缓冲区 2332 字节。若产品只使用 Q 级 Byte 码，最大数据为 1663 字节；请按实际扫码枪配置确定上限。

# 3：命令实现

```c
	// start offline program with barcode
	extern bool powerwriter_at_offline_start_with_barcode(
        S_ATChannel *ch,						//通道
        const char *barcode_string, 			//码值，字符串，烧录器根据格式解析
        E_BarcodeValueType value_type,			//码类型								
        E_BarcodeProgramType programming_type,	//码编程模式	
        uint32_t write_address,					//码写入地址
        bool align_enable,						//是否对齐
        uint16_t align_to_bytes,				//对齐到多少字节
        uint8_t align_padding_value				//对齐补什么数据
    );
```

设备响应约定：

- 本命令的行为与 `ATCmdStartOffline` 一致：设备接受时返回 `ATCmdStatusOK`，参数或状态错误时返回 `ATCmdStatusError`（携带错误码）。
- 本命令本身不返回烧录进度；离线烧录进度通过 `ATCmdGetOfflineStatus` 查询。
- 码字符串以 NUL 结尾；property 长度是动态的：`m_cmdSize = offsetof(S_ATCmdStartOfflineWithBarcode, m_barcode_string) + strlen(m_barcode_string) + 1`，最大 2348 字节。
- 设备必须按 `m_cmdSize` 读取实际 property 长度，不能假定固定 2348；固定字段偏移仍为 0/4/8/12，字符串从偏移 16 开始，NUL 必须位于 property 末尾之前。
- CRC 和 AES 加密按帧的实际 payload 长度处理；AES 时 payload 会按 16 字节向上取整。例如 10 字符码：`m_cmdSize = 27`，未加密帧 47 字节，AES 帧 60 字节。

API 侧校验：

- `barcode_string` 为 NULL 或空字符串时返回 false（`ATErrorNullValue`）。
- 字符串长度超过 2331 字节时返回 false（`ATErrorSize`）。
- `value_type`、`programming_type`、对齐参数和写入地址不做固定范围限制；AT core 原样下发，由固件按具体项目和目标芯片处理。这样可兼容定制项目的扩展值，协议层不预知固件的支持范围。

> **地址注意**：`write_address` 是数据码的写入地址，属于应用数据，协议层无法预知安全位置。C#、Python API 和 CLI 均要求显式传入该参数；本文示例使用 `0x08001000`，仅作示例，不代表默认值。GUI 为方便测试预填 `0x08001000`，但启动前必须确认实际地址。实际写入地址必须按目标芯片和应用工程的 Flash 布局确定，并避开固件区、向量表和工程已占用区域；`0x08000000` 通常是芯片的中断向量表入口，写入会损坏固件，严禁使用。

