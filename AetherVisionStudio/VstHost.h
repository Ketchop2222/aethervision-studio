#pragma once
#pragma warning(disable: 4819)
#include "AppState.h"
#include <unordered_map>

namespace Vst3Minimal {
	struct TUID { uint8_t data[16]; };
	inline bool TuidMatch(const uint8_t* a, const uint8_t* b) { return memcmp(a, b, 16) == 0; }

	static const int32_t kResultOk = 0;
	static const int32_t kResultFalse = 1;
	static const int32_t kNoInterface = (int32_t)0x80004002;
	static const int32_t kNotImplemented = (int32_t)0x80004001;
	static const int32_t kInvalidArgument = (int32_t)0x80070057;

	static const uint64_t kSpeakerL = 1ULL << 0;
	static const uint64_t kSpeakerR = 1ULL << 1;
	static const uint64_t kSpeakerStereo = kSpeakerL | kSpeakerR;
	static const uint64_t kSpeakerM = 1ULL << 19;

	inline uint64_t DefaultSpeakerArrangementForChannels(int32_t ch) {
		if (ch <= 1) return kSpeakerM;
		if (ch == 2) return kSpeakerStereo;
		uint64_t mask = 0;
		int32_t n = std::clamp(ch, 1, 8);
		for (int32_t i = 0; i < n; ++i) mask |= (1ULL << i);
		return mask;
	}

	inline int32_t CountSpeakerChannels(uint64_t arr) {
		int32_t cnt = 0;
		while (arr) { cnt += (int32_t)(arr & 1ULL); arr >>= 1; }
		return cnt;
	}

	// Windows COM (COM_COMPATIBLE=1) VST3 IID 정의 (LE 우선, BE 폴백 병행)
	static const uint8_t IID_FUnknown[16] = { 0x00,0x00,0x00,0x00, 0x00,0x00, 0x00,0x00, 0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46 };
	static const uint8_t IID_IComponent_LE[16] = { 0x31,0xFF,0x31,0xE8, 0xD5,0xF2, 0x01,0x43, 0x92,0x8E,0xBB,0xEE,0x25,0x69,0x78,0x02 };
	static const uint8_t IID_IComponent_BE[16] = { 0xE8,0x31,0xFF,0x31, 0xF2,0xD5, 0x43,0x01, 0x92,0x8E,0xBB,0xEE,0x25,0x69,0x78,0x02 };
	// IAudioProcessor: 42043F99-B7DA-453C-A569-E79D9AAEC33D
	static const uint8_t IID_IAudioProcessor_LE[16] = { 0x99,0x3F,0x04,0x42, 0xDA,0xB7, 0x3C,0x45, 0xA5,0x69,0xE7,0x9D,0x9A,0xAE,0xC3,0x3D };
	static const uint8_t IID_IAudioProcessor_BE[16] = { 0x42,0x04,0x3F,0x99, 0xB7,0xDA, 0x45,0x3C, 0xA5,0x69,0xE7,0x9D,0x9A,0xAE,0xC3,0x3D };
	// IEditController: DCD7BBE3-7742-448D-A874-AACC979C759E
	static const uint8_t IID_IEditController_LE[16] = { 0xE3,0xBB,0xD7,0xDC, 0x42,0x77, 0x8D,0x44, 0xA8,0x74,0xAA,0xCC,0x97,0x9C,0x75,0x9E };
	static const uint8_t IID_IEditController_BE[16] = { 0xDC,0xD7,0xBB,0xE3, 0x77,0x42, 0x44,0x8D, 0xA8,0x74,0xAA,0xCC,0x97,0x9C,0x75,0x9E };
	static const uint8_t IID_IEditController_Alt_LE[16] = { 0x43,0xB2,0xD0,0xD7, 0xEB,0xD0, 0x10,0x45, 0x8B,0x82,0xE4,0x77,0x90,0x21,0xC6,0xC3 };
	// IConnectionPoint: 70A4156F-6E6E-4026-9891-48BFAA60D8D1
	static const uint8_t IID_IConnectionPoint_LE[16] = { 0x6F,0x15,0xA4,0x70, 0x6E,0x6E, 0x26,0x40, 0x98,0x91,0x48,0xBF,0xAA,0x60,0xD8,0xD1 };
	static const uint8_t IID_IConnectionPoint_BE[16] = { 0x70,0xA4,0x15,0x6F, 0x6E,0x6E, 0x40,0x26, 0x98,0x91,0x48,0xBF,0xAA,0x60,0xD8,0xD1 };
	// IComponentHandler: 93A0BEA3-0BD0-45DB-8E89-0B0CC1E46AC6
	static const uint8_t IID_IComponentHandler_LE[16] = { 0xA3,0xBE,0xA0,0x93, 0xD0,0x0B, 0xDB,0x45, 0x8E,0x89,0x0B,0x0C,0xC1,0xE4,0x6A,0xC6 };
	static const uint8_t IID_IComponentHandler_BE[16] = { 0x93,0xA0,0xBE,0xA3, 0x0B,0xD0, 0x45,0xDB, 0x8E,0x89,0x0B,0x0C,0xC1,0xE4,0x6A,0xC6 };
	// IPlugFrame: 367FAF01-AFA9-4693-8D4D-A2A0ED0882A3
	static const uint8_t IID_IPlugFrame_LE[16] = { 0x01,0xAF,0x7F,0x36, 0xA9,0xAF, 0x93,0x46, 0x8D,0x4D,0xA2,0xA0,0xED,0x08,0x82,0xA3 };
	static const uint8_t IID_IPlugFrame_BE[16] = { 0x36,0x7F,0xAF,0x01, 0xAF,0xA9, 0x46,0x93, 0x8D,0x4D,0xA2,0xA0,0xED,0x08,0x82,0xA3 };
	// IHostApplication: 58E595CC-DB2D-4969-8B6A-AF8C36A664E5
	static const uint8_t IID_IHostApplication_LE[16] = { 0xCC,0x95,0xE5,0x58, 0x2D,0xDB, 0x69,0x49, 0x8B,0x6A,0xAF,0x8C,0x36,0xA6,0x64,0xE5 };
	static const uint8_t IID_IHostApplication_BE[16] = { 0x58,0xE5,0x95,0xCC, 0xDB,0x2D, 0x49,0x69, 0x8B,0x6A,0xAF,0x8C,0x36,0xA6,0x64,0xE5 };
	// IParameterChanges: A4779663-0BB6-4A56-B443-84A8466FEB9D
	static const uint8_t IID_IParameterChanges_LE[16] = { 0x63,0x96,0x77,0xA4, 0xB6,0x0B, 0x56,0x4A, 0xB4,0x43,0x84,0xA8,0x46,0x6F,0xEB,0x9D };
	static const uint8_t IID_IParameterChanges_BE[16] = { 0xA4,0x77,0x96,0x63, 0x0B,0xB6, 0x4A,0x56, 0xB4,0x43,0x84,0xA8,0x46,0x6F,0xEB,0x9D };
	// IParamValueQueue: 01263A18-ED07-4F6F-98C9-D3564686F9BA
	static const uint8_t IID_IParamValueQueue_LE[16] = { 0x18,0x3A,0x26,0x01, 0x07,0xED, 0x6F,0x4F, 0x98,0xC9,0xD3,0x56,0x46,0x86,0xF9,0xBA };
	static const uint8_t IID_IParamValueQueue_BE[16] = { 0x01,0x26,0x3A,0x18, 0xED,0x07, 0x4F,0x6F, 0x98,0xC9,0xD3,0x56,0x46,0x86,0xF9,0xBA };
	// IBStream: C3BF6EA2-3099-4752-9B6B-F9901EE33E9B
	static const uint8_t IID_IBStream_LE[16] = { 0xA2,0x6E,0xBF,0xC3, 0x99,0x30, 0x52,0x47, 0x9B,0x6B,0xF9,0x90,0x1E,0xE3,0x3E,0x9B };
	static const uint8_t IID_IBStream_BE[16] = { 0xC3,0xBF,0x6E,0xA2, 0x30,0x99, 0x47,0x52, 0x9B,0x6B,0xF9,0x90,0x1E,0xE3,0x3E,0x9B };
	// IMessage: 936F033B-C6C0-47DB-BB08-82F813C1E613
	static const uint8_t IID_IMessage_LE[16] = { 0x3B,0x03,0x6F,0x93, 0xC0,0xC6, 0xDB,0x47, 0xBB,0x08,0x82,0xF8,0x13,0xC1,0xE6,0x13 };
	static const uint8_t IID_IMessage_BE[16] = { 0x93,0x6F,0x03,0x3B, 0xC6,0xC0, 0x47,0xDB, 0xBB,0x08,0x82,0xF8,0x13,0xC1,0xE6,0x13 };
	// IAttributeList: 1E5F0AEB-CC7F-4533-A254-401138AD5EE4
	static const uint8_t IID_IAttributeList_LE[16] = { 0xEB,0x0A,0x5F,0x1E, 0x7F,0xCC, 0x33,0x45, 0xA2,0x54,0x40,0x11,0x38,0xAD,0x5E,0xE4 };
	static const uint8_t IID_IAttributeList_BE[16] = { 0x1E,0x5F,0x0A,0xEB, 0xCC,0x7F, 0x45,0x33, 0xA2,0x54,0x40,0x11,0x38,0xAD,0x5E,0xE4 };

	// IPluginFactory2: 0007B650-F24B-4C0B-A464-EDB9F00B2ABB
	static const uint8_t IID_IPluginFactory2_LE[16] = { 0x50,0xB6,0x07,0x00, 0x4B,0xF2, 0x0B,0x4C, 0xA4,0x64, 0xED,0xB9,0xF0,0x0B,0x2A,0xBB };
	static const uint8_t IID_IPluginFactory2_BE[16] = { 0x00,0x07,0xB6,0x50, 0xF2,0x4B, 0x4C,0x0B, 0xA4,0x64, 0xED,0xB9,0xF0,0x0B,0x2A,0xBB };

	struct PClassInfo {
		uint8_t cid[16];
		int32_t cardinality;
		char category[32];
		char name[64];
	};

	struct PClassInfo2 {
		uint8_t  cid[16];
		int32_t  cardinality;
		char     category[32];
		char     name[64];
		uint32_t classFlags;
		char     subCategories[128];
		char     vendor[64];
		char     version[64];
		char     sdkVersion[64];
	};

	class FUnknown {
	public:
		virtual int32_t __stdcall queryInterface(const uint8_t* _iid, void** obj) = 0;
		virtual uint32_t __stdcall addRef() = 0;
		virtual uint32_t __stdcall release() = 0;
	};

	inline bool QueryInterfaceCompat(FUnknown* unk, const uint8_t* iid_le, const uint8_t* iid_be, void** outObj) {
		if (!unk || !outObj) return false;
		*outObj = nullptr;
		if (unk->queryInterface(iid_le, outObj) == 0 && *outObj != nullptr) return true;
		if (iid_be && unk->queryInterface(iid_be, outObj) == 0 && *outObj != nullptr) return true;
		return false;
	}

	// [VST3 상태 동기화용 메모리 스트림] Component의 초기 상태를 Controller에 전달하여 GUI가 먹통이 되지 않게 보장!
	class MemoryBStream : public FUnknown {
	public:
		std::vector<uint8_t> data;
		size_t pos = 0;
		int32_t __stdcall queryInterface(const uint8_t* _iid, void** obj) override {
			if (!_iid || !obj) return kInvalidArgument;
			if (TuidMatch(_iid, IID_FUnknown) || TuidMatch(_iid, IID_IBStream_LE) || TuidMatch(_iid, IID_IBStream_BE)) { *obj = this; return kResultOk; }
			*obj = nullptr; return kNoInterface;
		}
		uint32_t __stdcall addRef() override { return 1; }
		uint32_t __stdcall release() override { return 1; }
		virtual int32_t __stdcall read(void* buffer, int32_t numBytes, int32_t* numBytesRead) {
			if (!buffer || numBytes <= 0) { if (numBytesRead) *numBytesRead = 0; return 0; }
			size_t avail = (pos < data.size()) ? (data.size() - pos) : 0;
			size_t toRead = std::min((size_t)numBytes, avail);
			if (toRead > 0) memcpy(buffer, data.data() + pos, toRead);
			pos += toRead;
			if (numBytesRead) *numBytesRead = (int32_t)toRead;
			return 0;
		}
		virtual int32_t __stdcall write(void* buffer, int32_t numBytes, int32_t* numBytesWritten) {
			if (!buffer || numBytes <= 0) { if (numBytesWritten) *numBytesWritten = 0; return 0; }
			if (pos + numBytes > data.size()) data.resize(pos + numBytes);
			memcpy(data.data() + pos, buffer, numBytes);
			pos += numBytes;
			if (numBytesWritten) *numBytesWritten = numBytes;
			return 0;
		}
		virtual int32_t __stdcall seek(int64_t seekPos, int32_t mode, int64_t* result) {
			int64_t nextPos = (int64_t)pos;
			if (mode == 0) nextPos = seekPos;
			else if (mode == 1) nextPos += seekPos;
			else if (mode == 2) nextPos = (int64_t)data.size() + seekPos;
			pos = (size_t)std::clamp<int64_t>(nextPos, 0, (int64_t)data.size());
			if (result) *result = (int64_t)pos;
			return 0;
		}
		virtual int32_t __stdcall tell(int64_t* result) {
			if (result) *result = (int64_t)pos;
			return 0;
		}
	};

	// [핵심 해결 1] VST3 파라미터 변경 큐 구현 (GUI에서 노브 조작 시 오디오 엔진으로 값을 전달하고, 플러그인 미터 출력을 받음)
	class IParamValueQueue : public FUnknown {
	public:
		virtual uint32_t __stdcall getParameterId() = 0;
		virtual int32_t  __stdcall getPointCount() = 0;
		virtual int32_t  __stdcall getPoint(int32_t index, int32_t& sampleOffset, double& value) = 0;
		virtual int32_t  __stdcall addPoint(int32_t sampleOffset, double value, int32_t& index) = 0;
	};

	class IParameterChanges : public FUnknown {
	public:
		virtual int32_t __stdcall getParameterCount() = 0;
		virtual IParamValueQueue* __stdcall getParameterData(int32_t index) = 0;
		virtual IParamValueQueue* __stdcall addParameterData(const uint32_t& id, int32_t& index) = 0;
	};

	class HostParamValueQueue : public IParamValueQueue {
	public:
		static constexpr int32_t MAX_POINTS = 16;
		uint32_t paramId = 0;
		struct Point { int32_t offset; double val; };
		Point points[MAX_POINTS] = {};
		int32_t pointCount = 0;

		void reset(uint32_t id) { paramId = id; pointCount = 0; }

		int32_t __stdcall queryInterface(const uint8_t* _iid, void** obj) override {
			if (!_iid || !obj) return kInvalidArgument;
			if (TuidMatch(_iid, IID_FUnknown) || TuidMatch(_iid, IID_IParamValueQueue_LE) || TuidMatch(_iid, IID_IParamValueQueue_BE)) {
				*obj = static_cast<IParamValueQueue*>(this); return kResultOk;
			}
			*obj = nullptr; return kNoInterface;
		}
		uint32_t __stdcall addRef() override { return 1; }
		uint32_t __stdcall release() override { return 1; }
		uint32_t __stdcall getParameterId() override { return paramId; }
		int32_t  __stdcall getPointCount() override { return pointCount; }
		int32_t  __stdcall getPoint(int32_t index, int32_t& sampleOffset, double& value) override {
			if (index < 0 || index >= pointCount) return kInvalidArgument;
			sampleOffset = points[index].offset;
			value = points[index].val;
			return kResultOk;
		}
		int32_t  __stdcall addPoint(int32_t sampleOffset, double value, int32_t& index) override {
			if (pointCount >= MAX_POINTS) {
				index = MAX_POINTS - 1;
				points[index] = { sampleOffset, value };
				return kResultOk;
			}
			index = pointCount++;
			points[index] = { sampleOffset, value };
			return kResultOk;
		}
	};

	class HostParameterChanges : public IParameterChanges {
	public:
		static constexpr int32_t MAX_QUEUES = 64;
		HostParamValueQueue queues[MAX_QUEUES];
		int32_t queueCount = 0;

		int32_t __stdcall queryInterface(const uint8_t* _iid, void** obj) override {
			if (!_iid || !obj) return kInvalidArgument;
			if (TuidMatch(_iid, IID_FUnknown) || TuidMatch(_iid, IID_IParameterChanges_LE) || TuidMatch(_iid, IID_IParameterChanges_BE)) {
				*obj = static_cast<IParameterChanges*>(this); return kResultOk;
			}
			*obj = nullptr; return kNoInterface;
		}
		uint32_t __stdcall addRef() override { return 1; }
		uint32_t __stdcall release() override { return 1; }
		void clear() { queueCount = 0; }
		int32_t __stdcall getParameterCount() override { return queueCount; }
		IParamValueQueue* __stdcall getParameterData(int32_t index) override {
			if (index < 0 || index >= queueCount) return nullptr;
			return &queues[index];
		}
		IParamValueQueue* __stdcall addParameterData(const uint32_t& id, int32_t& index) override {
			for (int32_t i = 0; i < queueCount; ++i) {
				if (queues[i].paramId == id) { index = i; return &queues[i]; }
			}
			if (queueCount >= MAX_QUEUES) { index = -1; return nullptr; }
			index = queueCount++;
			queues[index].reset(id);
			return &queues[index];
		}
	};

	// VST3 표준 ABI 레이아웃 일치 ProcessContext 구조체 (Chord 4B + FrameRate 8B)
	struct Chord {
		uint8_t keyNote = 0;
		uint8_t rootNote = 0;
		int16_t chordMask = 0;
	};

	struct FrameRate {
		uint32_t framesPerSecond = 30;
		uint32_t flags = 0;
	};

	struct ProcessContext {
		enum StatesAndFlags : uint32_t {
			kPlaying = 1u << 1,
			kCycleActive = 1u << 2,
			kRecording = 1u << 3,
			kSystemTimeValid = 1u << 8,
			kProjectTimeMusicValid = 1u << 9,
			kTempoValid = 1u << 10,
			kBarPositionValid = 1u << 11,
			kCycleValid = 1u << 12,
			kTimeSigValid = 1u << 13,
			kSmpteValid = 1u << 14,
			kClockValid = 1u << 15,
			kContTimeValid = 1u << 17
		};

		uint32_t state = 0;
		double sampleRate = 48000.0;
		int64_t projectTimeSamples = 0;
		int64_t systemTime = 0;
		int64_t continousTimeSamples = 0;
		double projectTimeMusic = 0.0;
		double barPositionMusic = 0.0;
		double cycleStartMusic = 0.0;
		double cycleEndMusic = 0.0;
		double tempo = 128.0;
		int32_t timeSigNumerator = 4;
		int32_t timeSigDenominator = 4;
		Chord chord;
		int32_t smpteOffsetSubframes = 0;
		FrameRate frameRate;
		int32_t samplesToNextClock = 0;
	};

	class IPluginFactory : public FUnknown {
	public:
		virtual int32_t __stdcall getFactoryInfo(void* info) = 0;
		virtual int32_t __stdcall countClasses() = 0;
		virtual int32_t __stdcall getClassInfo(int32_t index, PClassInfo* info) = 0;
		virtual int32_t __stdcall createInstance(const uint8_t* cid, const uint8_t* _iid, void** obj) = 0;
	};

	class IPluginFactory2 : public IPluginFactory {
	public:
		virtual int32_t __stdcall getClassInfo2(int32_t index, PClassInfo2* info) = 0;
	};

	struct ViewRect { int32_t left, top, right, bottom; };

	class IPlugFrame;
	class IPlugView : public FUnknown {
	public:
		virtual int32_t __stdcall isPlatformTypeSupported(const char* type) = 0;
		virtual int32_t __stdcall attached(void* parent, const char* type) = 0;
		virtual int32_t __stdcall removed() = 0;
		virtual int32_t __stdcall onWheel(float distance) = 0;
		virtual int32_t __stdcall onKeyDown(uint16_t key, int16_t keyCode, int16_t modifiers) = 0;
		virtual int32_t __stdcall onKeyUp(uint16_t key, int16_t keyCode, int16_t modifiers) = 0;
		virtual int32_t __stdcall getSize(ViewRect* size) = 0;
		virtual int32_t __stdcall onSize(ViewRect* newSize) = 0;
		virtual int32_t __stdcall onFocus(uint8_t state) = 0;
		virtual int32_t __stdcall setFrame(IPlugFrame* frame) = 0;
		virtual int32_t __stdcall canResize() = 0;
		virtual int32_t __stdcall checkSizeConstraint(ViewRect* rect) = 0;
	};

	class IPlugFrame : public FUnknown {
	public:
		virtual int32_t __stdcall resizeView(IPlugView* view, ViewRect* newSize) = 0;
	};

	// VST3 표준 IAttributeList / IMessage 인터페이스 (Component <-> Controller 메시지 통신 필수 구현)
	class IAttributeList : public FUnknown {
	public:
		virtual int32_t __stdcall setInt(const char* id, int64_t value) = 0;
		virtual int32_t __stdcall getInt(const char* id, int64_t& value) = 0;
		virtual int32_t __stdcall setFloat(const char* id, double value) = 0;
		virtual int32_t __stdcall getFloat(const char* id, double& value) = 0;
		virtual int32_t __stdcall setString(const char* id, const uint16_t* string) = 0;
		virtual int32_t __stdcall getString(const char* id, uint16_t* string, uint32_t sizeInBytes) = 0;
		virtual int32_t __stdcall setBinary(const char* id, const void* data, uint32_t sizeInBytes) = 0;
		virtual int32_t __stdcall getBinary(const char* id, const void*& data, uint32_t& sizeInBytes) = 0;
	};

	class IMessage : public FUnknown {
	public:
		virtual const char* __stdcall getMessageID() = 0;
		virtual void __stdcall setMessageID(const char* id) = 0;
		virtual IAttributeList* __stdcall getAttributes() = 0;
	};

	class HostAttributeListImpl : public IAttributeList {
	public:
		std::atomic<uint32_t> refCount{ 1 };
		std::mutex attrMutex;
		std::unordered_map<std::string, int64_t> intMap;
		std::unordered_map<std::string, double> floatMap;
		std::unordered_map<std::string, std::vector<uint16_t>> strMap;
		std::unordered_map<std::string, std::vector<uint8_t>> binMap;

		int32_t __stdcall queryInterface(const uint8_t* _iid, void** obj) override {
			if (!_iid || !obj) return kInvalidArgument;
			if (TuidMatch(_iid, IID_FUnknown) || TuidMatch(_iid, IID_IAttributeList_LE) || TuidMatch(_iid, IID_IAttributeList_BE)) {
				addRef();
				*obj = static_cast<IAttributeList*>(this);
				return kResultOk;
			}
			*obj = nullptr;
			return kNoInterface;
		}
		uint32_t __stdcall addRef() override {
			return refCount.fetch_add(1, std::memory_order_relaxed) + 1;
		}
		uint32_t __stdcall release() override {
			uint32_t prev = refCount.fetch_sub(1, std::memory_order_acq_rel);
			if (prev <= 1) {
				delete this;
				return 0;
			}
			return prev - 1;
		}
		int32_t __stdcall setInt(const char* id, int64_t value) override {
			if (!id) return kInvalidArgument;
			std::lock_guard<std::mutex> lk(attrMutex);
			intMap[id] = value;
			return kResultOk;
		}
		int32_t __stdcall getInt(const char* id, int64_t& value) override {
			if (!id) return kInvalidArgument;
			std::lock_guard<std::mutex> lk(attrMutex);
			auto it = intMap.find(id);
			if (it == intMap.end()) return kResultFalse;
			value = it->second;
			return kResultOk;
		}
		int32_t __stdcall setFloat(const char* id, double value) override {
			if (!id) return kInvalidArgument;
			std::lock_guard<std::mutex> lk(attrMutex);
			floatMap[id] = value;
			return kResultOk;
		}
		int32_t __stdcall getFloat(const char* id, double& value) override {
			if (!id) return kInvalidArgument;
			std::lock_guard<std::mutex> lk(attrMutex);
			auto it = floatMap.find(id);
			if (it == floatMap.end()) return kResultFalse;
			value = it->second;
			return kResultOk;
		}
		int32_t __stdcall setString(const char* id, const uint16_t* string) override {
			if (!id) return kInvalidArgument;
			std::vector<uint16_t> buf;
			if (string) {
				size_t len = 0;
				while (len < 65535 && string[len] != 0) ++len;
				buf.assign(string, string + len);
			}
			buf.push_back(0);
			std::lock_guard<std::mutex> lk(attrMutex);
			strMap[id] = std::move(buf);
			return kResultOk;
		}
		int32_t __stdcall getString(const char* id, uint16_t* string, uint32_t sizeInBytes) override {
			if (!id || !string || sizeInBytes < sizeof(uint16_t)) return kInvalidArgument;
			std::lock_guard<std::mutex> lk(attrMutex);
			auto it = strMap.find(id);
			if (it == strMap.end()) return kResultFalse;
			size_t maxChars = sizeInBytes / sizeof(uint16_t);
			const auto& src = it->second;
			size_t copyChars = std::min(maxChars - 1, src.empty() ? (size_t)0 : (src.size() - 1));
			if (copyChars > 0) memcpy(string, src.data(), copyChars * sizeof(uint16_t));
			string[copyChars] = 0;
			return kResultOk;
		}
		int32_t __stdcall setBinary(const char* id, const void* data, uint32_t sizeInBytes) override {
			if (!id) return kInvalidArgument;
			std::vector<uint8_t> buf;
			if (data && sizeInBytes > 0) {
				const uint8_t* p = static_cast<const uint8_t*>(data);
				buf.assign(p, p + sizeInBytes);
			}
			std::lock_guard<std::mutex> lk(attrMutex);
			binMap[id] = std::move(buf);
			return kResultOk;
		}
		int32_t __stdcall getBinary(const char* id, const void*& data, uint32_t& sizeInBytes) override {
			if (!id) return kInvalidArgument;
			std::lock_guard<std::mutex> lk(attrMutex);
			auto it = binMap.find(id);
			if (it == binMap.end()) return kResultFalse;
			data = it->second.empty() ? nullptr : it->second.data();
			sizeInBytes = (uint32_t)it->second.size();
			return kResultOk;
		}
	};

	class HostMessageImpl : public IMessage {
	public:
		std::atomic<uint32_t> refCount{ 1 };
		std::string msgId;
		HostAttributeListImpl* attrs = nullptr;

		HostMessageImpl() {
			attrs = new HostAttributeListImpl();
		}
		~HostMessageImpl() {
			if (attrs) {
				attrs->release();
				attrs = nullptr;
			}
		}

		int32_t __stdcall queryInterface(const uint8_t* _iid, void** obj) override {
			if (!_iid || !obj) return kInvalidArgument;
			if (TuidMatch(_iid, IID_FUnknown) || TuidMatch(_iid, IID_IMessage_LE) || TuidMatch(_iid, IID_IMessage_BE)) {
				addRef();
				*obj = static_cast<IMessage*>(this);
				return kResultOk;
			}
			*obj = nullptr;
			return kNoInterface;
		}
		uint32_t __stdcall addRef() override {
			return refCount.fetch_add(1, std::memory_order_relaxed) + 1;
		}
		uint32_t __stdcall release() override {
			uint32_t prev = refCount.fetch_sub(1, std::memory_order_acq_rel);
			if (prev <= 1) {
				delete this;
				return 0;
			}
			return prev - 1;
		}
		const char* __stdcall getMessageID() override {
			return msgId.c_str();
		}
		void __stdcall setMessageID(const char* id) override {
			msgId = id ? id : "";
		}
		IAttributeList* __stdcall getAttributes() override {
			return attrs;
		}
	};

	class IConnectionPoint : public FUnknown {
	public:
		virtual int32_t __stdcall connect(IConnectionPoint* other) = 0;
		virtual int32_t __stdcall disconnect(IConnectionPoint* other) = 0;
		virtual int32_t __stdcall notify(IMessage* message) = 0;
	};

	class IComponentHandler : public FUnknown {
	public:
		virtual int32_t __stdcall beginEdit(uint32_t id) = 0;
		virtual int32_t __stdcall performEdit(uint32_t id, double valueNormalized) = 0;
		virtual int32_t __stdcall endEdit(uint32_t id) = 0;
		virtual int32_t __stdcall restartComponent(int32_t flags) = 0;
	};

	struct BusInfo {
		int32_t mediaType;
		int32_t direction;
		int32_t channelCount;
		uint16_t name[128];
		int32_t busType;
		uint32_t flags;
	};

	class IComponent : public FUnknown {
	public:
		virtual int32_t __stdcall initialize(FUnknown* context) = 0;
		virtual int32_t __stdcall terminate() = 0;
		virtual int32_t __stdcall getControllerClassId(uint8_t* classId) = 0;
		virtual int32_t __stdcall setIoMode(int32_t mode) = 0;
		virtual int32_t __stdcall getBusCount(int32_t mediaType, int32_t dir) = 0;
		virtual int32_t __stdcall getBusInfo(int32_t mediaType, int32_t dir, int32_t index, BusInfo& bus) = 0;
		virtual int32_t __stdcall getRoutingInfo(void* inInfo, void* outInfo) = 0;
		virtual int32_t __stdcall activateBus(int32_t mediaType, int32_t dir, int32_t index, uint8_t state) = 0;
		virtual int32_t __stdcall setActive(uint8_t state) = 0;
		virtual int32_t __stdcall setState(void* state) = 0;
		virtual int32_t __stdcall getState(void* state) = 0;
	};

	class IEditController : public FUnknown {
	public:
		virtual int32_t __stdcall initialize(FUnknown* context) = 0;
		virtual int32_t __stdcall terminate() = 0;
		virtual int32_t __stdcall setComponentState(void* state) = 0;
		virtual int32_t __stdcall setState(void* state) = 0;
		virtual int32_t __stdcall getState(void* state) = 0;
		virtual int32_t __stdcall getParameterCount() = 0;
		virtual int32_t __stdcall getParameterInfo(int32_t paramIndex, void* info) = 0;
		virtual int32_t __stdcall getParamStringByValue(uint32_t id, double valueNormalized, void* string) = 0;
		virtual int32_t __stdcall getParamValueByString(uint32_t id, void* string, double& valueNormalized) = 0;
		virtual double  __stdcall normalizedParamToPlain(uint32_t id, double valueNormalized) = 0;
		virtual double  __stdcall plainParamToNormalized(uint32_t id, double plainValue) = 0;
		virtual double  __stdcall getParamNormalized(uint32_t id) = 0;
		virtual int32_t __stdcall setParamNormalized(uint32_t id, double value) = 0;
		virtual int32_t __stdcall setComponentHandler(IComponentHandler* handler) = 0;
		virtual IPlugView* __stdcall createView(const char* name) = 0;
	};

	struct ProcessSetup {
		int32_t processMode;
		int32_t symbolicSampleSize;
		int32_t maxSamplesPerBlock;
		double sampleRate;
	};

	struct AudioBusBuffers {
		int32_t numChannels;
		uint64_t silenceFlags;
		union {
			float** channelBuffers32;
			double** channelBuffers64;
		};
	};

	struct ProcessData {
		int32_t processMode;
		int32_t symbolicSampleSize;
		int32_t numSamples;
		int32_t numInputs;
		int32_t numOutputs;
		AudioBusBuffers* inputs;
		AudioBusBuffers* outputs;
		IParameterChanges* inputParameterChanges;
		IParameterChanges* outputParameterChanges;
		void* inputEvents;
		void* outputEvents;
		ProcessContext* processContext;
	};

	class IAudioProcessor : public FUnknown {
	public:
		virtual int32_t __stdcall setBusArrangements(uint64_t* inputs, int32_t numIns, uint64_t* outputs, int32_t numOuts) = 0;
		virtual int32_t __stdcall getBusArrangement(int32_t dir, int32_t index, uint64_t& arr) = 0;
		virtual int32_t __stdcall canProcessSampleSize(int32_t symbolicSampleSize) = 0;
		virtual uint32_t __stdcall getLatencySamples() = 0;
		virtual int32_t __stdcall setupProcessing(ProcessSetup& setup) = 0;
		virtual int32_t __stdcall setProcessing(uint8_t state) = 0;
		virtual int32_t __stdcall process(ProcessData& data) = 0;
		virtual uint32_t __stdcall getTailSamples() = 0;
	};

	// IHostApplication 전용 단일 상속 인터페이스 (slot 3 = getName, slot 4 = createInstance)
	class IHostApplication : public FUnknown {
	public:
		virtual int32_t __stdcall getName(uint16_t* name) = 0;
		virtual int32_t __stdcall createInstance(const uint8_t* cid, const uint8_t* _iid, void** obj) = 0;
	};

	class HostApplicationImpl : public IHostApplication {
	public:
		int32_t __stdcall queryInterface(const uint8_t* _iid, void** obj) override {
			if (!_iid || !obj) return kInvalidArgument;
			if (TuidMatch(_iid, IID_FUnknown) || TuidMatch(_iid, IID_IHostApplication_LE) || TuidMatch(_iid, IID_IHostApplication_BE)) {
				*obj = static_cast<IHostApplication*>(this);
				return kResultOk;
			}
			*obj = nullptr;
			return kNoInterface;
		}
		uint32_t __stdcall addRef() override { return 1; }
		uint32_t __stdcall release() override { return 1; }
		int32_t __stdcall getName(uint16_t* name) override {
			if (!name) return kInvalidArgument;
			const wchar_t* n = L"AetherVision Studio VST3 Host";
			wcsncpy((wchar_t*)name, n, 127);
			name[127] = 0;
			return kResultOk;
		}
		int32_t __stdcall createInstance(const uint8_t* cid, const uint8_t* _iid, void** obj) override {
			if (!obj) return kInvalidArgument;
			*obj = nullptr;
			const bool cidIsMsg = cid && (TuidMatch(cid, IID_IMessage_LE) || TuidMatch(cid, IID_IMessage_BE));
			const bool iidIsMsg = _iid && (TuidMatch(_iid, IID_IMessage_LE) || TuidMatch(_iid, IID_IMessage_BE));
			const bool cidIsAttr = cid && (TuidMatch(cid, IID_IAttributeList_LE) || TuidMatch(cid, IID_IAttributeList_BE));
			const bool iidIsAttr = _iid && (TuidMatch(_iid, IID_IAttributeList_LE) || TuidMatch(_iid, IID_IAttributeList_BE));
			const bool iidIsUnk = _iid && TuidMatch(_iid, IID_FUnknown);

			if (cidIsMsg || iidIsMsg) {
				if (iidIsMsg || iidIsUnk || !_iid) {
					HostMessageImpl* msg = new HostMessageImpl();
					*obj = static_cast<IMessage*>(msg);
					return kResultOk;
				}
				return kNoInterface;
			}
			if (cidIsAttr || iidIsAttr) {
				if (iidIsAttr || iidIsUnk || !_iid) {
					HostAttributeListImpl* al = new HostAttributeListImpl();
					*obj = static_cast<IAttributeList*>(al);
					return kResultOk;
				}
				return kNoInterface;
			}
			return kNotImplemented;
		}
	};

	// SEH (__try / __except) 보호 래퍼: C++ 객체 언와인딩 없는 POD 전용 함수로 분리해 서드파티 예외 격리
	inline bool SafeVstCallInitDll(bool(__stdcall* fn)(), unsigned long* outExcCode) {
		if (!fn) return true;
		__try {
			fn();
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			if (outExcCode) *outExcCode = GetExceptionCode();
			return false;
		}
	}

	inline bool SafeVstGetFactory(IPluginFactory* (__stdcall* fn)(), IPluginFactory** outFac, unsigned long* outExcCode) {
		if (!fn || !outFac) return false;
		*outFac = nullptr;
		__try {
			*outFac = fn();
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			if (outExcCode) *outExcCode = GetExceptionCode();
			*outFac = nullptr;
			return false;
		}
	}

	inline bool SafeVstCreateInstance(IPluginFactory* fac, const uint8_t* cid, const uint8_t* iid, void** outObj, int32_t* outRes, unsigned long* outExcCode) {
		if (!fac || !outObj) return false;
		*outObj = nullptr;
		if (outRes) *outRes = kNoInterface;
		__try {
			int32_t r = fac->createInstance(cid, iid, outObj);
			if (outRes) *outRes = r;
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			if (outExcCode) *outExcCode = GetExceptionCode();
			*outObj = nullptr;
			return false;
		}
	}

	inline bool SafeVstCompInitialize(IComponent* comp, FUnknown* hostUnk, int32_t* outRes, unsigned long* outExcCode) {
		if (!comp) return false;
		__try {
			int32_t r = comp->initialize(hostUnk);
			if (outRes) *outRes = r;
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			if (outExcCode) *outExcCode = GetExceptionCode();
			return false;
		}
	}

	inline bool SafeVstCtrlInitialize(IEditController* ctrl, FUnknown* hostUnk, int32_t* outRes, unsigned long* outExcCode) {
		if (!ctrl) return false;
		__try {
			int32_t r = ctrl->initialize(hostUnk);
			if (outRes) *outRes = r;
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			if (outExcCode) *outExcCode = GetExceptionCode();
			return false;
		}
	}

	inline bool SafeVstSetComponentHandler(IEditController* ctrl, IComponentHandler* handler, unsigned long* outExcCode) {
		if (!ctrl) return true;
		__try {
			ctrl->setComponentHandler(handler);
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			if (outExcCode) *outExcCode = GetExceptionCode();
			return false;
		}
	}

	inline bool SafeVstConnectPair(IConnectionPoint* compCP, IConnectionPoint* ctrlCP, unsigned long* outExcCode) {
		if (!compCP || !ctrlCP || compCP == ctrlCP) return true;
		__try {
			compCP->connect(ctrlCP);
			ctrlCP->connect(compCP);
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			if (outExcCode) *outExcCode = GetExceptionCode();
			return false;
		}
	}

	inline void SafeVstDisconnectPair(IConnectionPoint* compCP, IConnectionPoint* ctrlCP) {
		if (!compCP || !ctrlCP || compCP == ctrlCP) return;
		__try {
			compCP->disconnect(ctrlCP);
			ctrlCP->disconnect(compCP);
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
		}
	}

	inline bool SafeVstSyncComponentState(IComponent* comp, IEditController* ctrl, MemoryBStream* stream, unsigned long* outExcCode) {
		if (!comp || !ctrl || !stream) return true;
		__try {
			if (comp->getState(stream) == kResultOk && !stream->data.empty()) {
				stream->pos = 0;
				ctrl->setComponentState(stream);
			}
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			if (outExcCode) *outExcCode = GetExceptionCode();
			return false;
		}
	}

	inline bool SafeVstSetupAndActivate(IComponent* comp, IAudioProcessor* proc, ProcessSetup* setup,
		int32_t* outSetupRet, int32_t* outActiveRet, int32_t* outStartRet, unsigned long* outExcCode) {
		if (!comp || !proc || !setup) return false;
		__try {
			int32_t sr = proc->setupProcessing(*setup);
			int32_t ar = comp->setActive(1);
			int32_t pr = proc->setProcessing(1);
			if (outSetupRet) *outSetupRet = sr;
			if (outActiveRet) *outActiveRet = ar;
			if (outStartRet) *outStartRet = pr;
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			if (outExcCode) *outExcCode = GetExceptionCode();
			return false;
		}
	}

	inline void SafeVstReleaseUnknown(FUnknown* unk) {
		if (!unk) return;
		__try {
			unk->release();
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
		}
	}

	inline void SafeVstTerminateAndReleaseComp(IComponent* comp) {
		if (!comp) return;
		__try {
			comp->setActive(0);
			comp->terminate();
			comp->release();
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
		}
	}

	inline void SafeVstTerminateAndReleaseCtrl(IEditController* ctrl, bool doTerminate) {
		if (!ctrl) return;
		__try {
			if (doTerminate) ctrl->terminate();
			ctrl->release();
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
		}
	}

	inline void SafeVstStopAndReleaseProc(IAudioProcessor* proc) {
		if (!proc) return;
		__try {
			proc->setProcessing(0);
			proc->release();
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
		}
	}

	inline void SafeVstViewOnSize(IPlugView* view, ViewRect* vr) {
		if (!view || !vr) return;
		__try {
			view->onSize(vr);
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
		}
	}

	inline int32_t SafeVstViewAttached(IPlugView* view, void* parentHwnd) {
		if (!view || !parentHwnd) return kInvalidArgument;
		__try {
			return view->attached(parentHwnd, "HWND");
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
			return kResultFalse;
		}
	}

	inline void SafeVstViewDetachAndRelease(IPlugView* view) {
		if (!view) return;
		__try {
			// VST3 표준 해제 순서: removed() -> setFrame(nullptr) -> release()
			view->removed();
			view->setFrame(nullptr);
			view->release();
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {
		}
	}
}

inline Vst3Minimal::HostApplicationImpl g_VstHostApp;

struct VstParamEditEvent {
	uint32_t id;
	double val;
};

struct VstRackSlot;

// 슬롯별 전용 IPlugFrame 구현 (각 에디터 창 리사이즈 독립 처리)
class SlotPlugFrameImpl : public Vst3Minimal::IPlugFrame {
public:
	VstRackSlot* ownerSlot = nullptr;
	int32_t __stdcall queryInterface(const uint8_t* _iid, void** obj) override {
		if (!_iid || !obj) return Vst3Minimal::kInvalidArgument;
		if (Vst3Minimal::TuidMatch(_iid, Vst3Minimal::IID_FUnknown)
			|| Vst3Minimal::TuidMatch(_iid, Vst3Minimal::IID_IPlugFrame_LE)
			|| Vst3Minimal::TuidMatch(_iid, Vst3Minimal::IID_IPlugFrame_BE)) {
			*obj = static_cast<Vst3Minimal::IPlugFrame*>(this);
			return Vst3Minimal::kResultOk;
		}
		*obj = nullptr;
		return Vst3Minimal::kNoInterface;
	}
	uint32_t __stdcall addRef() override { return 1; }
	uint32_t __stdcall release() override { return 1; }
	int32_t __stdcall resizeView(Vst3Minimal::IPlugView* view, Vst3Minimal::ViewRect* newSize) override;
};

// 슬롯별 전용 ComponentHandler (GUI에서 노브를 돌릴 때 해당 슬롯의 오디오 스레드로 파라미터 변경값을 즉시 큐잉)
class SlotComponentHandler : public Vst3Minimal::IComponentHandler {
public:
	VstRackSlot* ownerSlot = nullptr;
	int32_t __stdcall queryInterface(const uint8_t* _iid, void** obj) override {
		if (!_iid || !obj) return Vst3Minimal::kInvalidArgument;
		if (Vst3Minimal::TuidMatch(_iid, Vst3Minimal::IID_FUnknown)
			|| Vst3Minimal::TuidMatch(_iid, Vst3Minimal::IID_IComponentHandler_LE)
			|| Vst3Minimal::TuidMatch(_iid, Vst3Minimal::IID_IComponentHandler_BE)) {
			*obj = static_cast<Vst3Minimal::IComponentHandler*>(this);
			return Vst3Minimal::kResultOk;
		}
		*obj = nullptr;
		return Vst3Minimal::kNoInterface;
	}
	uint32_t __stdcall addRef() override { return 1; }
	uint32_t __stdcall release() override { return 1; }
	int32_t __stdcall beginEdit(uint32_t) override { return Vst3Minimal::kResultOk; }
	int32_t __stdcall performEdit(uint32_t id, double valueNormalized) override;
	int32_t __stdcall endEdit(uint32_t) override { return Vst3Minimal::kResultOk; }
	int32_t __stdcall restartComponent(int32_t) override { return Vst3Minimal::kResultOk; }
};

struct VstRackSlot {
	bool enabled = true;
	bool loaded = false;
	std::string path = "";
	std::string pluginName = "Empty Slot";
	float mix = 1.0f;

	HMODULE hModule = NULL;
	Vst3Minimal::IPluginFactory* factory = nullptr;
	Vst3Minimal::IComponent* component = nullptr;
	Vst3Minimal::IAudioProcessor* processor = nullptr;
	Vst3Minimal::IEditController* controller = nullptr;
	Vst3Minimal::IConnectionPoint* compCP = nullptr;
	Vst3Minimal::IConnectionPoint* ctrlCP = nullptr;
	Vst3Minimal::IPlugView* view = nullptr;
	HWND editorHwnd = NULL;
	std::atomic<bool> pendingCloseGui{ false };
	bool separateController = false;
	double configuredSampleRate = 48000.0;
	std::atomic<double> pendingSampleRate{ 0.0 };
	int32_t numInBuses = 1;
	int32_t numOutBuses = 1;
	int32_t inBusChannels[8] = { 2, 2, 2, 2, 2, 2, 2, 2 };
	int32_t outBusChannels[8] = { 2, 2, 2, 2, 2, 2, 2, 2 };
	bool inBusActive[8] = { true, false, false, false, false, false, false, false };
	bool outBusActive[8] = { true, false, false, false, false, false, false, false };

	// 슬롯별 실시간 진단 상태
	bool procOk = false;
	std::string diagStatus = "Idle";
	std::atomic<int32_t> lastProcessRet{ 0 };
	std::atomic<uint64_t> processCallCount{ 0 };
	std::atomic<float> diagInPeak{ 0.0f };
	std::atomic<float> diagOutPeak{ 0.0f };

	SlotPlugFrameImpl plugFrame;
	SlotComponentHandler slotHandler;
	std::mutex paramMutex;
	std::vector<VstParamEditEvent> pendingParams;
	Vst3Minimal::HostParameterChanges inParamChanges;
	Vst3Minimal::HostParameterChanges outParamChanges;
};

inline const int MAX_VST_SLOTS = 4;
inline VstRackSlot g_VstSlots[MAX_VST_SLOTS];

inline int32_t __stdcall SlotPlugFrameImpl::resizeView(Vst3Minimal::IPlugView* view, Vst3Minimal::ViewRect* newSize) {
	if (!view || !newSize) return Vst3Minimal::kInvalidArgument;
	if (ownerSlot && ownerSlot->editorHwnd && IsWindow(ownerSlot->editorHwnd)) {
		int w = std::max(200, (int)(newSize->right - newSize->left));
		int h = std::max(150, (int)(newSize->bottom - newSize->top));
		RECT rc = { 0, 0, w, h };
		AdjustWindowRect(&rc, (DWORD)GetWindowLongPtrA(ownerSlot->editorHwnd, GWL_STYLE), FALSE);
		SetWindowPos(ownerSlot->editorHwnd, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	}
	Vst3Minimal::SafeVstViewOnSize(view, newSize);
	return Vst3Minimal::kResultOk;
}

inline int32_t __stdcall SlotComponentHandler::performEdit(uint32_t id, double valueNormalized) {
	if (ownerSlot) {
		{
			std::lock_guard<std::mutex> lk(ownerSlot->paramMutex);
			ownerSlot->pendingParams.push_back({ id, valueNormalized });
		}
		if (ownerSlot->controller) {
			ownerSlot->controller->setParamNormalized(id, valueNormalized);
		}
	}
	return Vst3Minimal::kResultOk;
}

inline LRESULT CALLBACK VstEditorWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	if (msg == WM_SIZE) {
		for (int i = 0; i < MAX_VST_SLOTS; ++i) {
			if (g_VstSlots[i].editorHwnd == hwnd && g_VstSlots[i].view && !g_VstSlots[i].pendingCloseGui.load(std::memory_order_acquire)) {
				Vst3Minimal::ViewRect vr = { 0, 0, LOWORD(lParam), HIWORD(lParam) };
				Vst3Minimal::SafeVstViewOnSize(g_VstSlots[i].view, &vr);
			}
		}
	}
	else if (msg == WM_CLOSE) {
		// Part A-1: WM_CLOSE 내부에서는 오디오 락·COM 해제·DestroyWindow를 동기 호출하지 않고
		// 즉시 숨김 처리 + 지연 닫기 플래그만 세워 메인 루프의 안전한 프레임 경계에서 정리 (데드락 원천 차단)
		for (int i = 0; i < MAX_VST_SLOTS; ++i) {
			if (g_VstSlots[i].editorHwnd == hwnd) {
				ShowWindow(hwnd, SW_HIDE);
				g_VstSlots[i].pendingCloseGui.store(true, std::memory_order_release);
				if (g_Window) {
					HWND mainHwnd = glfwGetWin32Window(g_Window);
					if (mainHwnd && IsWindow(mainHwnd)) {
						EnableWindow(mainHwnd, TRUE);
						SetForegroundWindow(mainHwnd);
					}
				}
				return 0;
			}
		}
		ShowWindow(hwnd, SW_HIDE);
		return 0;
	}
	return DefWindowProcA(hwnd, msg, wParam, lParam);
}

// 반드시 메인 스레드에서 audioMutex를 점유하지 않은 상태로 호출해야 함
inline void CloseVstEditorWindow(int slotIdx) {
	if (slotIdx < 0 || slotIdx >= MAX_VST_SLOTS) return;
	VstRackSlot& slot = g_VstSlots[slotIdx];
	slot.pendingCloseGui.store(false, std::memory_order_release);

	Vst3Minimal::IPlugView* viewToRelease = slot.view;
	HWND hwndToDestroy = slot.editorHwnd;
	slot.view = nullptr;
	slot.editorHwnd = NULL;

	if (hwndToDestroy && IsWindow(hwndToDestroy)) {
		ShowWindow(hwndToDestroy, SW_HIDE);
	}
	if (viewToRelease) {
		Vst3Minimal::SafeVstViewDetachAndRelease(viewToRelease);
	}
	if (hwndToDestroy && IsWindow(hwndToDestroy)) {
		DestroyWindow(hwndToDestroy);
	}
	EnsureMainGlContextCurrent(g_Window);
	if (g_Window) {
		HWND mainHwnd = glfwGetWin32Window(g_Window);
		if (mainHwnd && IsWindow(mainHwnd)) {
			EnableWindow(mainHwnd, TRUE);
			SetForegroundWindow(mainHwnd);
		}
	}
}

// 메인 스레드 프레임 경계에서 지연된 VST3 에디터 창 닫기 요청을 안전하게 수행 (audioMutex 미점유)
inline void ServicePendingVstGuiCloses() {
	for (int i = 0; i < MAX_VST_SLOTS; ++i) {
		if (g_VstSlots[i].pendingCloseGui.exchange(false, std::memory_order_acq_rel)) {
			CloseVstEditorWindow(i);
		}
	}
	EnsureMainGlContextCurrent(g_Window);
}

inline void OpenVstEditorWindow(int slotIdx) {
	if (slotIdx < 0 || slotIdx >= MAX_VST_SLOTS) return;
	VstRackSlot& slot = g_VstSlots[slotIdx];
	if (!slot.loaded) return;
	if (slot.pendingCloseGui.exchange(false, std::memory_order_acq_rel)) {
		CloseVstEditorWindow(slotIdx);
	}
	if (!slot.controller) {
		g_ErrorMessage = Tr("VST3 플러그인의 IEditController 인터페이스를 찾을 수 없습니다.",
			"Failed to locate the VST3 plugin's IEditController interface.");
		g_ShowError = true;
		return;
	}
	if (slot.editorHwnd != NULL && IsWindow(slot.editorHwnd)) {
		ShowWindow(slot.editorHwnd, SW_RESTORE);
		SetForegroundWindow(slot.editorHwnd);
		EnsureMainGlContextCurrent(g_Window);
		return;
	}

	Vst3Minimal::IPlugView* v = slot.controller->createView("editor");
	if (!v) v = slot.controller->createView(nullptr);
	if (!v) {
		g_ErrorMessage = Tr("이 VST3 플러그인은 커스텀 GUI 에디터(IPlugView)를 생성하지 않았습니다.",
			"This VST3 plugin did not create a custom GUI editor (IPlugView).");
		g_ShowError = true;
		return;
	}

	Vst3Minimal::ViewRect vr = { 0, 0, 850, 540 };
	v->getSize(&vr);
	int w = (vr.right > vr.left) ? (vr.right - vr.left) : 850;
	int h = (vr.bottom > vr.top) ? (vr.bottom - vr.top) : 540;
	w = std::clamp(w, 320, 2560);
	h = std::clamp(h, 200, 1600);

	static bool classRegistered = false;
	if (!classRegistered) {
		WNDCLASSA wc = { 0 };
		wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
		wc.lpfnWndProc = VstEditorWndProc;
		wc.hInstance = GetModuleHandleA(NULL);
		wc.lpszClassName = "AetherWaveVst3Wnd";
		wc.hCursor = LoadCursor(NULL, IDC_ARROW);
		wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
		RegisterClassA(&wc);
		classRegistered = true;
	}

	DWORD winStyle = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
	RECT rc = { 0, 0, w, h };
	AdjustWindowRect(&rc, winStyle, FALSE);
	std::string title = "VST3 Editor - " + slot.pluginName;

	// Part A-1: 메인 GLFW 창이 모달 잠금되지 않도록 독립 비모달 탑레벨 창(hwndParent = NULL)으로 생성
	HWND hwnd = CreateWindowExA(WS_EX_APPWINDOW, "AetherWaveVst3Wnd", title.c_str(), winStyle,
		180 + slotIdx * 40, 120 + slotIdx * 40, rc.right - rc.left, rc.bottom - rc.top,
		NULL, NULL, GetModuleHandleA(NULL), NULL);

	if (hwnd) {
		slot.editorHwnd = hwnd;
		slot.view = v;
		slot.pendingCloseGui.store(false, std::memory_order_release);
		slot.plugFrame.ownerSlot = &slot;
		v->setFrame(&slot.plugFrame);

		ShowWindow(hwnd, SW_SHOW);
		UpdateWindow(hwnd);

		if (Vst3Minimal::SafeVstViewAttached(v, (void*)hwnd) != 0) {
			CloseVstEditorWindow(slotIdx);
			EnsureMainGlContextCurrent(g_Window);
			g_ErrorMessage = Tr("VST3 플러그인 GUI를 윈도우(HWND)에 연결할 수 없습니다.",
				"Failed to attach the VST3 plugin GUI to the native window (HWND).");
			g_ShowError = true;
			return;
		}

		EnsureMainGlContextCurrent(g_Window);
		Vst3Minimal::ViewRect afterRect = { 0, 0, w, h };
		if (v->getSize(&afterRect) == 0 && afterRect.right > afterRect.left && afterRect.bottom > afterRect.top) {
			int nw = afterRect.right - afterRect.left;
			int nh = afterRect.bottom - afterRect.top;
			if (nw != w || nh != h) {
				RECT nrc = { 0, 0, nw, nh };
				AdjustWindowRect(&nrc, winStyle, FALSE);
				SetWindowPos(hwnd, HWND_TOP, 0, 0, nrc.right - nrc.left, nrc.bottom - nrc.top, SWP_NOMOVE);
			}
		}
		SetForegroundWindow(hwnd);
		EnsureMainGlContextCurrent(g_Window);
	}
	else {
		Vst3Minimal::SafeVstReleaseUnknown(v);
		EnsureMainGlContextCurrent(g_Window);
	}
}

inline void UnloadVstSlot(int slotIdx) {
	if (slotIdx < 0 || slotIdx >= MAX_VST_SLOTS) return;
	CloseVstEditorWindow(slotIdx);

	std::lock_guard<std::mutex> lock(audioMutex);
	VstRackSlot& slot = g_VstSlots[slotIdx];
	if (slot.compCP && slot.ctrlCP) {
		Vst3Minimal::SafeVstDisconnectPair(slot.compCP, slot.ctrlCP);
	}
	if (slot.compCP) { Vst3Minimal::SafeVstReleaseUnknown(slot.compCP); slot.compCP = nullptr; }
	if (slot.ctrlCP) { Vst3Minimal::SafeVstReleaseUnknown(slot.ctrlCP); slot.ctrlCP = nullptr; }

	if (slot.processor) {
		Vst3Minimal::SafeVstStopAndReleaseProc(slot.processor);
		slot.processor = nullptr;
	}
	if (slot.controller) {
		Vst3Minimal::SafeVstTerminateAndReleaseCtrl(slot.controller, slot.separateController);
		slot.controller = nullptr;
	}
	if (slot.component) {
		Vst3Minimal::SafeVstTerminateAndReleaseComp(slot.component);
		slot.component = nullptr;
	}
	if (slot.factory) {
		Vst3Minimal::SafeVstReleaseUnknown(slot.factory);
		slot.factory = nullptr;
	}
	if (slot.hModule) {
		typedef bool(__stdcall* ExitDllProc)();
		ExitDllProc exitDll = (ExitDllProc)GetProcAddress(slot.hModule, "ExitDll");
		unsigned long exc = 0;
		if (exitDll) Vst3Minimal::SafeVstCallInitDll(exitDll, &exc);
		FreeLibrary(slot.hModule);
		slot.hModule = NULL;
	}
	slot.loaded = false;
	slot.procOk = false;
	slot.diagStatus = "Idle";
	slot.lastProcessRet.store(0, std::memory_order_relaxed);
	slot.processCallCount.store(0, std::memory_order_relaxed);
	slot.diagInPeak.store(0.0f, std::memory_order_relaxed);
	slot.diagOutPeak.store(0.0f, std::memory_order_relaxed);
	slot.pendingSampleRate.store(0.0, std::memory_order_relaxed);
	slot.numInBuses = 1;
	slot.numOutBuses = 1;
	for (int b = 0; b < 8; ++b) {
		slot.inBusChannels[b] = 2;
		slot.outBusChannels[b] = 2;
		slot.inBusActive[b] = (b == 0);
		slot.outBusActive[b] = (b == 0);
	}
	slot.pluginName = "Empty Slot";
	slot.path = "";
	EnsureMainGlContextCurrent(g_Window);
}

inline std::string ResolveVst3BinaryPath(const std::string& inputPath) {
	DWORD attr = GetFileAttributesA(inputPath.c_str());
	if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
		size_t slash = inputPath.find_last_of("\\/");
		std::string baseName = (slash != std::string::npos) ? inputPath.substr(slash + 1) : inputPath;
		std::string candidate = inputPath + "\\Contents\\x86_64-win\\" + baseName;
		if (GetFileAttributesA(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) return candidate;
	}
	return inputPath;
}

inline void LoadVst3PluginToSlot(int slotIdx, std::string path, float sampleRate) {
	if (slotIdx < 0 || slotIdx >= MAX_VST_SLOTS || path.empty()) return;
	UnloadVstSlot(slotIdx);

	if (sampleRate <= 0.0f) sampleRate = 48000.0f;

	std::string binPath = ResolveVst3BinaryPath(path);
	HMODULE hMod = LoadLibraryA(binPath.c_str());
	if (!hMod) {
		g_ErrorMessage = std::string(Tr("VST3 파일을 로드할 수 없습니다 (64-bit VST3 플러그인인지 확인해 주세요):\n",
			"Failed to load VST3 binary (please verify it is a 64-bit VST3 plugin):\n")) + binPath;
		g_ShowError = true;
		return;
	}

	typedef bool(__stdcall* InitDllProc)();
	InitDllProc initDll = (InitDllProc)GetProcAddress(hMod, "InitDll");
	unsigned long sehCode = 0;
	if (initDll && !Vst3Minimal::SafeVstCallInitDll(initDll, &sehCode)) {
		FreeLibrary(hMod);
		char hexBuf[32]; snprintf(hexBuf, sizeof(hexBuf), "0x%08lX", sehCode);
		g_VstSlots[slotIdx].procOk = false;
		g_VstSlots[slotIdx].diagStatus = std::string("ERR: InitDll exception ") + hexBuf;
		g_ErrorMessage = std::string(Tr("VST3 플러그인 초기화(InitDll) 중 예외가 발생해 로드를 안전하게 중단했습니다.\n(예외 코드: ",
			"Exception during VST3 InitDll; slot load safely aborted.\n(Code: ")) + hexBuf + ")";
		g_ShowError = true;
		return;
	}

	typedef Vst3Minimal::IPluginFactory* (__stdcall* GetFactoryProc)();
	GetFactoryProc getFactory = (GetFactoryProc)GetProcAddress(hMod, "GetPluginFactory");
	if (!getFactory) {
		FreeLibrary(hMod);
		g_ErrorMessage = Tr("유효한 VST3 엔트리 포인트(GetPluginFactory)를 찾을 수 없습니다.",
			"Could not find a valid VST3 entry point (GetPluginFactory).");
		g_ShowError = true;
		return;
	}

	Vst3Minimal::IPluginFactory* fac = nullptr;
	if (!Vst3Minimal::SafeVstGetFactory(getFactory, &fac, &sehCode) || !fac) {
		FreeLibrary(hMod);
		g_VstSlots[slotIdx].procOk = false;
		g_VstSlots[slotIdx].diagStatus = "ERR: GetPluginFactory failed";
		g_ErrorMessage = Tr("VST3 플러그인 팩토리(GetPluginFactory) 획득에 실패했습니다.",
			"Failed to acquire VST3 plugin factory (GetPluginFactory).");
		g_ShowError = true;
		return;
	}

	int32_t numClasses = fac->countClasses();
	Vst3Minimal::IPluginFactory2* fac2 = nullptr;
	Vst3Minimal::QueryInterfaceCompat(fac, Vst3Minimal::IID_IPluginFactory2_LE, Vst3Minimal::IID_IPluginFactory2_BE, (void**)&fac2);

	Vst3Minimal::IComponent* comp = nullptr;
	Vst3Minimal::IAudioProcessor* proc = nullptr;
	Vst3Minimal::IEditController* ctrl = nullptr;
	Vst3Minimal::IConnectionPoint* compCP = nullptr;
	Vst3Minimal::IConnectionPoint* ctrlCP = nullptr;
	bool sepCtrl = false;
	bool compInitialized = false;
	bool rejectedInstrumentClass = false;
	bool hasExplicitFxSubCat = false;
	std::string foundName = "VST3 Effect";

	auto cleanupOnError = [&]() {
		if (compCP && ctrlCP) {
			Vst3Minimal::SafeVstDisconnectPair(compCP, ctrlCP);
		}
		if (compCP) { Vst3Minimal::SafeVstReleaseUnknown(compCP); compCP = nullptr; }
		if (ctrlCP) { Vst3Minimal::SafeVstReleaseUnknown(ctrlCP); ctrlCP = nullptr; }
		if (proc) { Vst3Minimal::SafeVstStopAndReleaseProc(proc); proc = nullptr; }
		if (ctrl) { Vst3Minimal::SafeVstTerminateAndReleaseCtrl(ctrl, sepCtrl); ctrl = nullptr; }
		if (comp) {
			if (compInitialized) Vst3Minimal::SafeVstTerminateAndReleaseComp(comp);
			else Vst3Minimal::SafeVstReleaseUnknown(comp);
			comp = nullptr;
		}
		if (fac2) { Vst3Minimal::SafeVstReleaseUnknown(fac2); fac2 = nullptr; }
		if (fac) { Vst3Minimal::SafeVstReleaseUnknown(fac); fac = nullptr; }
		typedef bool(__stdcall* ExitDllProc)();
		ExitDllProc exitDll = (ExitDllProc)GetProcAddress(hMod, "ExitDll");
		unsigned long exc = 0;
		if (exitDll) Vst3Minimal::SafeVstCallInitDll(exitDll, &exc);
		FreeLibrary(hMod);
	};

	auto toLowerAscii = [](const char* s) -> std::string {
		std::string out;
		if (!s) return out;
		out.reserve(strlen(s));
		for (const char* p = s; *p; ++p) {
			unsigned char c = (unsigned char)*p;
			out.push_back((c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : (char)c);
		}
		return out;
	};

	for (int32_t i = 0; i < numClasses; ++i) {
		Vst3Minimal::PClassInfo ci = { 0 };
		if (fac->getClassInfo(i, &ci) == 0) {
			if (strcmp(ci.category, "Audio Module Class") == 0 && !comp) {
				// Part A-1: IPluginFactory2::getClassInfo2()로 subCategories 검사 — Effect 전용 허용, Instrument/Generator 차단
				bool classExplicitFx = false;
				if (fac2) {
					Vst3Minimal::PClassInfo2 ci2 = { 0 };
					if (fac2->getClassInfo2(i, &ci2) == Vst3Minimal::kResultOk) {
						std::string subLow = toLowerAscii(ci2.subCategories);
						bool hasFx = (subLow.find("fx") != std::string::npos);
						bool hasInstOrGen = (subLow.find("instrument") != std::string::npos) || (subLow.find("generator") != std::string::npos);
						if (hasInstOrGen && !hasFx) {
							rejectedInstrumentClass = true;
							continue;
						}
						if (hasFx) classExplicitFx = true;
					}
				}

				foundName = ci.name;
				int32_t cr = Vst3Minimal::kNoInterface;
				bool okCall = Vst3Minimal::SafeVstCreateInstance(fac, ci.cid, Vst3Minimal::IID_IComponent_LE, (void**)&comp, &cr, &sehCode);
				if (okCall && (cr != 0 || !comp)) {
					okCall = Vst3Minimal::SafeVstCreateInstance(fac, ci.cid, Vst3Minimal::IID_IComponent_BE, (void**)&comp, &cr, &sehCode);
				}
				if (okCall && (cr != 0 || !comp)) {
					okCall = Vst3Minimal::SafeVstCreateInstance(fac, ci.cid, Vst3Minimal::IID_FUnknown, (void**)&comp, &cr, &sehCode);
				}
				if (!okCall) {
					cleanupOnError();
					char hexBuf[32]; snprintf(hexBuf, sizeof(hexBuf), "0x%08lX", sehCode);
					g_VstSlots[slotIdx].procOk = false;
					g_VstSlots[slotIdx].diagStatus = std::string("ERR: createInstance exception ") + hexBuf;
					g_ErrorMessage = std::string(Tr("VST3 인스턴스 생성 중 예외가 발생해 로드를 안전하게 중단했습니다.\n(예외 코드: ",
						"Exception while instantiating VST3 component; load safely aborted.\n(Code: ")) + hexBuf + ")";
					g_ShowError = true;
					return;
				}
				if (comp) {
					hasExplicitFxSubCat = classExplicitFx;
				}
			}
		}
	}

	if (!comp) {
		cleanupOnError();
		if (rejectedInstrumentClass) {
			g_VstSlots[slotIdx].procOk = false;
			g_VstSlots[slotIdx].diagStatus = "ERR: Instrument/Generator rejected";
			g_ErrorMessage = Tr("오디오 이펙트(Effect) VST3 플러그인만 로드할 수 있습니다. 악기/제너레이터(Instrument/Generator) 플러그인은 지원되지 않습니다.",
				"Only Audio Effect VST3 plugins can be loaded. Instrument/Generator plugins are not supported.");
		}
		else {
			g_ErrorMessage = Tr("VST3 Audio Module Class를 생성할 수 없습니다.",
				"Failed to instantiate the VST3 Audio Module Class.");
		}
		g_ShowError = true;
		return;
	}

	Vst3Minimal::FUnknown* hostUnk = static_cast<Vst3Minimal::FUnknown*>(&g_VstHostApp);
	int32_t compInitRes = Vst3Minimal::kResultFalse;
	if (!Vst3Minimal::SafeVstCompInitialize(comp, hostUnk, &compInitRes, &sehCode) || compInitRes != Vst3Minimal::kResultOk) {
		cleanupOnError();
		char hexBuf[32]; snprintf(hexBuf, sizeof(hexBuf), "0x%08lX", sehCode);
		g_VstSlots[slotIdx].procOk = false;
		g_VstSlots[slotIdx].diagStatus = (sehCode != 0)
			? (std::string("ERR: comp->initialize exc ") + hexBuf)
			: ("ERR: comp->initialize(" + std::to_string(compInitRes) + ")");
		g_ErrorMessage = std::string(Tr("VST3 컴포넌트 초기화(initialize)에 실패했습니다.\n(",
			"VST3 component initialization failed.\n(")) + g_VstSlots[slotIdx].diagStatus + ")";
		g_ShowError = true;
		return;
	}
	compInitialized = true;

	// 추가 방어: IPluginFactory2 미제공 또는 subCategories 공백 플러그인의 메인 오디오 입력 버스 수(0 = 제너레이터) 검증
	if (!hasExplicitFxSubCat) {
		int32_t audioInBusCount = comp->getBusCount(0, 0);
		if (audioInBusCount <= 0) {
			cleanupOnError();
			g_VstSlots[slotIdx].procOk = false;
			g_VstSlots[slotIdx].diagStatus = "ERR: Generator (0 audio inputs)";
			g_ErrorMessage = Tr("오디오 이펙트(Effect) VST3 플러그인만 로드할 수 있습니다. 악기/제너레이터(Instrument/Generator) 플러그인은 지원되지 않습니다.",
				"Only Audio Effect VST3 plugins can be loaded. Instrument/Generator plugins are not supported.");
			g_ShowError = true;
			return;
		}
	}
	if (fac2) { Vst3Minimal::SafeVstReleaseUnknown(fac2); fac2 = nullptr; }

	Vst3Minimal::QueryInterfaceCompat(comp, Vst3Minimal::IID_IAudioProcessor_LE, Vst3Minimal::IID_IAudioProcessor_BE, (void**)&proc);
	if (!proc) {
		cleanupOnError();
		g_VstSlots[slotIdx].procOk = false;
		g_VstSlots[slotIdx].diagStatus = "ERR: QueryInterface(IAudioProcessor) failed";
		g_ErrorMessage = Tr("VST3 플러그인에서 IAudioProcessor 인터페이스를 가져오지 못했습니다.\n(오디오 처리 인터페이스 미지원 또는 COM IID 불일치)",
			"Failed to acquire IAudioProcessor from the VST3 plugin.\n(Audio processing interface unsupported or COM IID mismatch)");
		g_ShowError = true;
		return;
	}

	if (!Vst3Minimal::QueryInterfaceCompat(comp, Vst3Minimal::IID_IEditController_LE, Vst3Minimal::IID_IEditController_BE, (void**)&ctrl)) {
		comp->queryInterface(Vst3Minimal::IID_IEditController_Alt_LE, (void**)&ctrl);
	}

	if (!ctrl) {
		uint8_t ctrlCid[16] = { 0 };
		if (comp->getControllerClassId(ctrlCid) == Vst3Minimal::kResultOk) {
			int32_t cr = Vst3Minimal::kNoInterface;
			bool okCall = Vst3Minimal::SafeVstCreateInstance(fac, ctrlCid, Vst3Minimal::IID_IEditController_LE, (void**)&ctrl, &cr, &sehCode);
			if (okCall && (cr != Vst3Minimal::kResultOk || !ctrl)) {
				okCall = Vst3Minimal::SafeVstCreateInstance(fac, ctrlCid, Vst3Minimal::IID_IEditController_BE, (void**)&ctrl, &cr, &sehCode);
			}
			if (okCall && (cr != Vst3Minimal::kResultOk || !ctrl)) {
				okCall = Vst3Minimal::SafeVstCreateInstance(fac, ctrlCid, Vst3Minimal::IID_FUnknown, (void**)&ctrl, &cr, &sehCode);
			}
			if (okCall && ctrl) {
				int32_t cInit = 0;
				if (!Vst3Minimal::SafeVstCtrlInitialize(ctrl, hostUnk, &cInit, &sehCode)) {
					cleanupOnError();
					char hexBuf[32]; snprintf(hexBuf, sizeof(hexBuf), "0x%08lX", sehCode);
					g_VstSlots[slotIdx].procOk = false;
					g_VstSlots[slotIdx].diagStatus = std::string("ERR: ctrl->initialize exc ") + hexBuf;
					g_ErrorMessage = std::string(Tr("VST3 에디트 컨트롤러 초기화 중 예외가 발생해 로드를 안전하게 중단했습니다.\n(예외 코드: ",
						"Exception during VST3 controller initialization; load safely aborted.\n(Code: ")) + hexBuf + ")";
					g_ShowError = true;
					return;
				}
				sepCtrl = true;
			}
		}
	}

	if (!ctrl) {
		for (int32_t i = 0; i < numClasses; ++i) {
			Vst3Minimal::PClassInfo ci = { 0 };
			if (fac->getClassInfo(i, &ci) == Vst3Minimal::kResultOk && strcmp(ci.category, "Component Controller Class") == 0) {
				int32_t cr = Vst3Minimal::kNoInterface;
				bool okCall = Vst3Minimal::SafeVstCreateInstance(fac, ci.cid, Vst3Minimal::IID_IEditController_LE, (void**)&ctrl, &cr, &sehCode);
				if (okCall && (cr != Vst3Minimal::kResultOk || !ctrl)) {
					okCall = Vst3Minimal::SafeVstCreateInstance(fac, ci.cid, Vst3Minimal::IID_FUnknown, (void**)&ctrl, &cr, &sehCode);
				}
				if (okCall && ctrl) {
					int32_t cInit = 0;
					Vst3Minimal::SafeVstCtrlInitialize(ctrl, hostUnk, &cInit, &sehCode);
					sepCtrl = true;
					break;
				}
			}
		}
	}

	// [VST3 표준 초기화 순서]
	// 1) ctrl->setComponentHandler(...)
	g_VstSlots[slotIdx].slotHandler.ownerSlot = &g_VstSlots[slotIdx];
	if (ctrl) {
		sehCode = 0;
		if (!Vst3Minimal::SafeVstSetComponentHandler(ctrl, &g_VstSlots[slotIdx].slotHandler, &sehCode)) {
			cleanupOnError();
			char hexBuf[32]; snprintf(hexBuf, sizeof(hexBuf), "0x%08lX", sehCode);
			g_VstSlots[slotIdx].procOk = false;
			g_VstSlots[slotIdx].diagStatus = std::string("ERR: setComponentHandler exc ") + hexBuf;
			g_ErrorMessage = std::string(Tr("VST3 핸들러 등록 중 예외가 발생해 로드를 안전하게 중단했습니다.\n(예외 코드: ",
				"Exception during VST3 setComponentHandler; load safely aborted.\n(Code: ")) + hexBuf + ")";
			g_ShowError = true;
			return;
		}
	}

	// 2) 동일 COM 객체 중복 연결 방지(FUnknown 비교) 후 IConnectionPoint 연결 (connect)
	if (comp && ctrl) {
		Vst3Minimal::FUnknown* compUnk = nullptr;
		Vst3Minimal::FUnknown* ctrlUnk = nullptr;
		comp->queryInterface(Vst3Minimal::IID_FUnknown, (void**)&compUnk);
		ctrl->queryInterface(Vst3Minimal::IID_FUnknown, (void**)&ctrlUnk);
		bool isSameObject = (compUnk != nullptr && compUnk == ctrlUnk) || ((void*)comp == (void*)ctrl);
		if (compUnk) Vst3Minimal::SafeVstReleaseUnknown(compUnk);
		if (ctrlUnk) Vst3Minimal::SafeVstReleaseUnknown(ctrlUnk);

		if (!isSameObject) {
			Vst3Minimal::QueryInterfaceCompat(comp, Vst3Minimal::IID_IConnectionPoint_LE, Vst3Minimal::IID_IConnectionPoint_BE, (void**)&compCP);
			Vst3Minimal::QueryInterfaceCompat(ctrl, Vst3Minimal::IID_IConnectionPoint_LE, Vst3Minimal::IID_IConnectionPoint_BE, (void**)&ctrlCP);
			if (compCP && ctrlCP && compCP != ctrlCP) {
				sehCode = 0;
				if (!Vst3Minimal::SafeVstConnectPair(compCP, ctrlCP, &sehCode)) {
					cleanupOnError();
					char hexBuf[32]; snprintf(hexBuf, sizeof(hexBuf), "0x%08lX", sehCode);
					g_VstSlots[slotIdx].procOk = false;
					g_VstSlots[slotIdx].diagStatus = std::string("ERR: IConnectionPoint::connect exc ") + hexBuf;
					g_ErrorMessage = std::string(Tr("VST3 플러그인 내부 통신(IConnectionPoint) 연결 중 예외가 발생해 슬롯 로드를 안전하게 중단했습니다.\n(예외 코드: ",
						"Exception while connecting VST3 Component/Controller (IConnectionPoint); slot load safely aborted.\n(Code: ")) + hexBuf + ")";
					g_ShowError = true;
					return;
				}
			}
			else {
				if (compCP) { Vst3Minimal::SafeVstReleaseUnknown(compCP); compCP = nullptr; }
				if (ctrlCP) { Vst3Minimal::SafeVstReleaseUnknown(ctrlCP); ctrlCP = nullptr; }
			}
		}
	}

	// 3) Component 초기 바이너리 상태를 읽어 Controller에 동기화 (getState -> setComponentState)
	if (comp && ctrl) {
		Vst3Minimal::MemoryBStream stateStream;
		sehCode = 0;
		Vst3Minimal::SafeVstSyncComponentState(comp, ctrl, &stateStream, &sehCode);
	}

	// 버스 개수 및 각 버스의 실제 BusInfo / SpeakerArrangement 조회 (모노/스테레오/보조 사이드체인 포함)
	int32_t inBuses = std::clamp(comp->getBusCount(0, 0), 0, 8);
	int32_t outBuses = std::clamp(comp->getBusCount(0, 1), 0, 8);
	if (inBuses == 0 && outBuses == 0) {
		inBuses = 1;
		outBuses = 1;
	}

	int32_t inBusCh[8] = { 2, 2, 2, 2, 2, 2, 2, 2 };
	int32_t outBusCh[8] = { 2, 2, 2, 2, 2, 2, 2, 2 };
	bool inBusAct[8] = { false, false, false, false, false, false, false, false };
	bool outBusAct[8] = { false, false, false, false, false, false, false, false };
	std::vector<uint64_t> inArr(std::max(1, inBuses), Vst3Minimal::kSpeakerStereo);
	std::vector<uint64_t> outArr(std::max(1, outBuses), Vst3Minimal::kSpeakerStereo);

	for (int32_t b = 0; b < inBuses; ++b) {
		Vst3Minimal::BusInfo bi = {};
		int32_t ch = 2;
		if (comp->getBusInfo(0, 0, b, bi) == Vst3Minimal::kResultOk && bi.channelCount > 0) {
			ch = std::clamp(bi.channelCount, 1, 8);
		}
		uint64_t curArr = 0;
		if (proc->getBusArrangement(0, b, curArr) == Vst3Minimal::kResultOk && curArr != 0) {
			int32_t arrCh = Vst3Minimal::CountSpeakerChannels(curArr);
			if (b == 0) {
				// 메인 입력 버스는 스테레오(2ch) 우선, 모노 전용이면 모노(1ch) 유지
				inArr[b] = (ch == 1) ? Vst3Minimal::kSpeakerM : ((ch == 2) ? Vst3Minimal::kSpeakerStereo : curArr);
			}
			else {
				inArr[b] = curArr;
				if (arrCh > 0) ch = std::clamp(arrCh, 1, 8);
			}
		}
		else {
			inArr[b] = Vst3Minimal::DefaultSpeakerArrangementForChannels(ch);
		}
		inBusCh[b] = std::clamp(Vst3Minimal::CountSpeakerChannels(inArr[b]), 1, 8);
	}

	for (int32_t b = 0; b < outBuses; ++b) {
		Vst3Minimal::BusInfo bi = {};
		int32_t ch = 2;
		if (comp->getBusInfo(0, 1, b, bi) == Vst3Minimal::kResultOk && bi.channelCount > 0) {
			ch = std::clamp(bi.channelCount, 1, 8);
		}
		uint64_t curArr = 0;
		if (proc->getBusArrangement(1, b, curArr) == Vst3Minimal::kResultOk && curArr != 0) {
			int32_t arrCh = Vst3Minimal::CountSpeakerChannels(curArr);
			if (b == 0) {
				outArr[b] = (ch == 1) ? Vst3Minimal::kSpeakerM : ((ch == 2) ? Vst3Minimal::kSpeakerStereo : curArr);
			}
			else {
				outArr[b] = curArr;
				if (arrCh > 0) ch = std::clamp(arrCh, 1, 8);
			}
		}
		else {
			outArr[b] = Vst3Minimal::DefaultSpeakerArrangementForChannels(ch);
		}
		outBusCh[b] = std::clamp(Vst3Minimal::CountSpeakerChannels(outArr[b]), 1, 8);
	}

	int32_t can32 = proc->canProcessSampleSize(0);
	if (can32 != Vst3Minimal::kResultOk) {
		cleanupOnError();
		g_VstSlots[slotIdx].procOk = false;
		g_VstSlots[slotIdx].diagStatus = "ERR: 32-bit float unsupported (" + std::to_string(can32) + ")";
		g_ErrorMessage = std::string(Tr("VST3 플러그인이 32-bit float 오디오 처리(kSample32)를 지원하지 않습니다. (코드: ",
			"This VST3 plugin does not support 32-bit float audio processing (kSample32). (Code: ")) + std::to_string(can32) + ")";
		g_ShowError = true;
		return;
	}

	int32_t busArrRet = proc->setBusArrangements(
		inBuses > 0 ? inArr.data() : nullptr, inBuses,
		outBuses > 0 ? outArr.data() : nullptr, outBuses);
	bool busArrFallback = (busArrRet != Vst3Minimal::kResultOk);

	// 플러그인이 확정 보유한 실제 버스 채널 수를 재조회 (setBusArrangements 거절 시 기본 버스 구성 유지 폴백)
	for (int32_t b = 0; b < inBuses; ++b) {
		uint64_t finalArr = 0;
		Vst3Minimal::BusInfo bi = {};
		if (proc->getBusArrangement(0, b, finalArr) == Vst3Minimal::kResultOk && finalArr != 0) {
			inBusCh[b] = std::clamp(Vst3Minimal::CountSpeakerChannels(finalArr), 1, 8);
		}
		else if (comp->getBusInfo(0, 0, b, bi) == Vst3Minimal::kResultOk && bi.channelCount > 0) {
			inBusCh[b] = std::clamp(bi.channelCount, 1, 8);
		}
	}
	for (int32_t b = 0; b < outBuses; ++b) {
		uint64_t finalArr = 0;
		Vst3Minimal::BusInfo bi = {};
		if (proc->getBusArrangement(1, b, finalArr) == Vst3Minimal::kResultOk && finalArr != 0) {
			outBusCh[b] = std::clamp(Vst3Minimal::CountSpeakerChannels(finalArr), 1, 8);
		}
		else if (comp->getBusInfo(0, 1, b, bi) == Vst3Minimal::kResultOk && bi.channelCount > 0) {
			outBusCh[b] = std::clamp(bi.channelCount, 1, 8);
		}
	}

	// 메인 버스(index 0) 활성화, 보조/사이드체인 버스는 비활성화(무음 버퍼 제공)
	for (int32_t b = 0; b < inBuses; ++b) {
		bool wantActive = (b == 0);
		int32_t actRet = comp->activateBus(0, 0, b, wantActive ? 1 : 0);
		inBusAct[b] = wantActive && (actRet == Vst3Minimal::kResultOk || actRet == Vst3Minimal::kNotImplemented);
	}
	for (int32_t b = 0; b < outBuses; ++b) {
		bool wantActive = (b == 0);
		int32_t actRet = comp->activateBus(0, 1, b, wantActive ? 1 : 0);
		outBusAct[b] = wantActive && (actRet == Vst3Minimal::kResultOk || actRet == Vst3Minimal::kNotImplemented);
	}

	Vst3Minimal::ProcessSetup setup = { 0, 0, 8192, (double)sampleRate };
	int32_t setupRet = Vst3Minimal::kResultFalse;
	int32_t activeRet = Vst3Minimal::kResultFalse;
	int32_t procStartRet = Vst3Minimal::kResultFalse;
	sehCode = 0;
	if (!Vst3Minimal::SafeVstSetupAndActivate(comp, proc, &setup, &setupRet, &activeRet, &procStartRet, &sehCode)) {
		cleanupOnError();
		char hexBuf[32]; snprintf(hexBuf, sizeof(hexBuf), "0x%08lX", sehCode);
		g_VstSlots[slotIdx].procOk = false;
		g_VstSlots[slotIdx].diagStatus = std::string("ERR: activate exc ") + hexBuf;
		g_ErrorMessage = std::string(Tr("VST3 오디오 프로세서 활성화 중 예외가 발생해 슬롯 로드를 안전하게 중단했습니다.\n(예외 코드: ",
			"Exception while activating VST3 audio processor; slot load safely aborted.\n(Code: ")) + hexBuf + ")";
		g_ShowError = true;
		return;
	}

	bool procStartAllowed = (procStartRet == Vst3Minimal::kResultOk
		|| procStartRet == Vst3Minimal::kResultFalse
		|| procStartRet == Vst3Minimal::kNotImplemented);

	if (setupRet != Vst3Minimal::kResultOk || activeRet != Vst3Minimal::kResultOk || !procStartAllowed) {
		cleanupOnError();
		std::string errDetail = "setup=" + std::to_string(setupRet)
			+ ", active=" + std::to_string(activeRet)
			+ ", start=" + std::to_string(procStartRet);
		g_VstSlots[slotIdx].procOk = false;
		g_VstSlots[slotIdx].diagStatus = "ERR: " + errDetail;
		g_ErrorMessage = std::string(Tr("VST3 오디오 프로세서 활성화에 실패했습니다.\n(",
			"Failed to activate VST3 audio processor.\n(")) + errDetail + ")";
		g_ShowError = true;
		return;
	}

	{
		std::lock_guard<std::mutex> lock(audioMutex);
		VstRackSlot& slot = g_VstSlots[slotIdx];
		slot.hModule = hMod;
		slot.factory = fac;
		slot.component = comp;
		slot.processor = proc;
		slot.controller = ctrl;
		slot.compCP = compCP;
		slot.ctrlCP = ctrlCP;
		slot.separateController = sepCtrl;
		slot.pluginName = foundName;
		slot.path = path;
		slot.configuredSampleRate = (double)sampleRate;
		slot.pendingSampleRate.store(0.0, std::memory_order_relaxed);
		slot.numInBuses = inBuses;
		slot.numOutBuses = outBuses;
		for (int b = 0; b < 8; ++b) {
			slot.inBusChannels[b] = inBusCh[b];
			slot.outBusChannels[b] = outBusCh[b];
			slot.inBusActive[b] = inBusAct[b];
			slot.outBusActive[b] = outBusAct[b];
		}
		slot.procOk = true;
		slot.diagStatus = busArrFallback ? "Ready (Default Bus Fallback)" : "Ready";
		slot.lastProcessRet.store(0, std::memory_order_relaxed);
		slot.processCallCount.store(0, std::memory_order_relaxed);
		slot.diagInPeak.store(0.0f, std::memory_order_relaxed);
		slot.diagOutPeak.store(0.0f, std::memory_order_relaxed);
		slot.loaded = true;
		slot.enabled = true;
	}

	OpenVstEditorWindow(slotIdx);
}