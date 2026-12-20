#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <roapi.h>
#include <winstring.h>
#include <wrl/client.h>
#include <xaudio2.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <fcntl.h>
#include <io.h>
#include <string>

using Microsoft::WRL::ComPtr;

// Windows' per-application audio policy is an IInspectable interface. Its setter
// follows 19 earlier methods on both the Windows 10 and 11 interface revisions.
struct AppAudioPolicy : IInspectable {
    virtual void Slot00() = 0; virtual void Slot01() = 0; virtual void Slot02() = 0;
    virtual void Slot03() = 0; virtual void Slot04() = 0; virtual void Slot05() = 0;
    virtual void Slot06() = 0; virtual void Slot07() = 0; virtual void Slot08() = 0;
    virtual void Slot09() = 0; virtual void Slot10() = 0; virtual void Slot11() = 0;
    virtual void Slot12() = 0; virtual void Slot13() = 0; virtual void Slot14() = 0;
    virtual void Slot15() = 0; virtual void Slot16() = 0; virtual void Slot17() = 0;
    virtual void Slot18() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpoint(UINT32, EDataFlow, ERole, HSTRING) = 0;
};

struct WinString {
    HSTRING value{};
    explicit WinString(const std::wstring& text) {
        WindowsCreateString(text.c_str(), static_cast<UINT32>(text.size()), &value);
    }
    ~WinString() { WindowsDeleteString(value); }
};

std::string utf8(const wchar_t* text) {
    const auto size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return {};
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), size, nullptr, nullptr);
    result.pop_back();
    return result;
}

HRESULT listDevices() {
    ComPtr<IMMDeviceEnumerator> enumerator;
    auto hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&enumerator));
    if (FAILED(hr)) return hr;
    ComPtr<IMMDeviceCollection> devices;
    hr = enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &devices);
    if (FAILED(hr)) return hr;
    UINT count{};
    devices->GetCount(&count);
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        ComPtr<IPropertyStore> properties;
        PROPVARIANT name{};
        LPWSTR id{};
        if (SUCCEEDED(devices->Item(i, &device)) && SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties)) &&
            SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &name)) && name.vt == VT_LPWSTR &&
            SUCCEEDED(device->GetId(&id))) {
            std::printf("%s\t%s\n", utf8(id).c_str(), utf8(name.pwszVal).c_str());
        }
        CoTaskMemFree(id);
        PropVariantClear(&name);
    }
    return S_OK;
}

HRESULT route(UINT32 pid, const std::wstring& id) {
    if (!pid) return E_INVALIDARG;
    WinString name(L"Windows.Media.Internal.AudioPolicyConfig");
    const IID windows11{0xab3d4648,0xe242,0x459f,{0xb0,0x2f,0x54,0x1c,0x70,0x30,0x63,0x24}};
    const IID windows10{0x2a59116d,0x6c4f,0x45e0,{0xa7,0x4f,0x70,0x7e,0x3f,0xef,0x92,0x58}};
    ComPtr<AppAudioPolicy> policy;
    auto hr = RoGetActivationFactory(name.value, windows11, reinterpret_cast<void**>(policy.GetAddressOf()));
    if (FAILED(hr)) hr = RoGetActivationFactory(name.value, windows10, reinterpret_cast<void**>(policy.ReleaseAndGetAddressOf()));
    if (FAILED(hr)) return hr;
    WinString device(id.empty() ? L"" : L"\\\\?\\SWD#MMDEVAPI#" + id + L"#{e6327cad-dcec-4949-ae8a-991e976a79d2}");
    for (const auto role : {eConsole, eMultimedia}) {
        hr = policy->SetEndpoint(pid, eRender, role, device.value);
        if (FAILED(hr)) return hr;
    }
    return S_OK;
}

HRESULT testOutput(const wchar_t* id) {
    ComPtr<IXAudio2> audio;
    auto hr = XAudio2Create(&audio);
    if (FAILED(hr)) return hr;
    IXAudio2MasteringVoice* output{};
    hr = audio->CreateMasteringVoice(&output, 1, 48000, 0, *id ? id : nullptr);
    if (FAILED(hr)) return hr;
    const WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, 48000, 96000, 2, 16, 0};
    IXAudio2SourceVoice* source{};
    hr = audio->CreateSourceVoice(&source, &format);
    if (SUCCEEDED(hr)) {
        std::array<short, 24000> samples{};
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const double seconds = double(i) / 48000.0;
            samples[i] = static_cast<short>(4600 * std::sin(3.14159265359 * double(i) / samples.size()) *
                std::sin(6.28318530718 * (seconds < .25 ? 440 : 660) * seconds));
        }
        XAUDIO2_BUFFER sample{};
        sample.AudioBytes = static_cast<UINT32>(sizeof(samples));
        sample.pAudioData = reinterpret_cast<const BYTE*>(samples.data());
        sample.Flags = XAUDIO2_END_OF_STREAM;
        hr = source->SubmitSourceBuffer(&sample);
        if (SUCCEEDED(hr)) hr = source->Start();
        if (SUCCEEDED(hr)) Sleep(600);
        source->DestroyVoice();
    }
    output->DestroyVoice();
    return hr;
}

HRESULT playVoice(const wchar_t* id) {
    ComPtr<IXAudio2> audio;
    auto hr = XAudio2Create(&audio);
    if (FAILED(hr)) return hr;
    IXAudio2MasteringVoice* output{};
    hr = audio->CreateMasteringVoice(&output, 1, 48000, 0, *id ? id : nullptr);
    if (FAILED(hr)) return hr;
    constexpr unsigned streams = 8, queue = 5, frameBytes = 640;
    struct Stream {
        IXAudio2SourceVoice* voice{};
        std::array<std::array<unsigned char, frameBytes>, queue> frames{};
        unsigned next{};
    };
    std::array<Stream, streams> state{};
    const WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, 16000, 32000, 2, 16, 0};
    _setmode(_fileno(stdin), _O_BINARY);
    std::array<unsigned char, frameBytes + 2> packet{};
    while (std::fread(packet.data(), 1, packet.size(), stdin) == packet.size()) {
        if (packet[0] >= streams || packet[1] > 100) continue;
        auto& stream = state[packet[0]];
        if (!stream.voice && FAILED(audio->CreateSourceVoice(&stream.voice, &format))) continue;
        XAUDIO2_VOICE_STATE status{};
        stream.voice->GetState(&status, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if (status.BuffersQueued >= queue - 1) continue;
        auto& buffer = stream.frames[stream.next];
        stream.next = (stream.next + 1) % queue;
        // Gain belongs to the audio frame. Applying it here keeps already queued samples unchanged.
        for (unsigned i = 0; i < frameBytes; i += 2) {
            const auto pcm = static_cast<short>(packet[i + 2] | (packet[i + 3] << 8));
            const auto scaled = static_cast<unsigned short>(pcm * int(packet[1]) / 100);
            buffer[i] = static_cast<unsigned char>(scaled);
            buffer[i + 1] = static_cast<unsigned char>(scaled >> 8);
        }
        XAUDIO2_BUFFER sample{};
        sample.AudioBytes = frameBytes;
        sample.pAudioData = buffer.data();
        stream.voice->SubmitSourceBuffer(&sample);
        stream.voice->Start();
    }
    for (auto& stream : state) if (stream.voice) stream.voice->DestroyVoice();
    output->DestroyVoice();
    return S_OK;
}

int wmain(int argc, wchar_t** argv) {
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    HRESULT hr = E_INVALIDARG;
    if (argc == 2 && std::wcscmp(argv[1], L"list") == 0) hr = listDevices();
    if (argc == 3 && std::wcscmp(argv[1], L"test") == 0) hr = testOutput(argv[2]);
    if (argc == 3 && std::wcscmp(argv[1], L"play") == 0) hr = playVoice(argv[2]);
    if (argc == 4 && std::wcscmp(argv[1], L"route") == 0) hr = route(std::wcstoul(argv[2], nullptr, 10), argv[3]);
    RoUninitialize();
    if (FAILED(hr)) std::fprintf(stderr, "Audio endpoint operation failed (0x%08lx).\n", hr);
    return FAILED(hr) ? 1 : 0;
}
