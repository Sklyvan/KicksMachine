// Takes the place of juce_core's network sources in the plugin (P5-PRV-001, D-522): the declared
// functions exist, because other JUCE code names them, and every one of them refuses. Included by the
// copy of juce_core.cpp that cmake/JuceWithoutNetwork.cmake writes; not a source file of its own.

namespace juce
{

StreamingSocket::StreamingSocket() {}
StreamingSocket::StreamingSocket (const String&, int, int, const SocketOptions&) {}
StreamingSocket::~StreamingSocket() {}
bool StreamingSocket::bindToPort (int)                                     { return false; }
bool StreamingSocket::bindToPort (int, const String&)                      { return false; }
int StreamingSocket::getBoundPort() const noexcept                         { return -1; }
bool StreamingSocket::connect (const String&, int, int)                    { return false; }
void StreamingSocket::close()                                              {}
bool StreamingSocket::isLocal() const noexcept                             { return false; }
int StreamingSocket::waitUntilReady (bool, int)                            { return -1; }
int StreamingSocket::read (void*, int, bool)                               { return -1; }
int StreamingSocket::write (const void*, int)                              { return -1; }
bool StreamingSocket::createListener (int, const String&)                  { return false; }
StreamingSocket* StreamingSocket::waitForNextConnection() const            { return nullptr; }

DatagramSocket::DatagramSocket (bool, const SocketOptions&) {}
DatagramSocket::~DatagramSocket() {}
bool DatagramSocket::bindToPort (int)                                      { return false; }
bool DatagramSocket::bindToPort (int, const String&)                       { return false; }
int DatagramSocket::getBoundPort() const noexcept                          { return -1; }
int DatagramSocket::waitUntilReady (bool, int)                             { return -1; }
int DatagramSocket::read (void*, int, bool)                                { return -1; }
int DatagramSocket::read (void*, int, bool, String&, int&)                 { return -1; }
int DatagramSocket::write (const String&, int, const void*, int)           { return -1; }
void DatagramSocket::shutdown()                                            {}
bool DatagramSocket::joinMulticast (const String&)                         { return false; }
bool DatagramSocket::leaveMulticast (const String&)                        { return false; }
bool DatagramSocket::setMulticastLoopbackEnabled (bool)                    { return false; }
bool DatagramSocket::setEnablePortReuse (bool)                             { return false; }

void MACAddress::findAllAddresses (Array<MACAddress>&)                     {}
void IPAddress::findAllAddresses (Array<IPAddress>&, bool)                 {}
IPAddress IPAddress::getInterfaceBroadcastAddress (const IPAddress&)       { return {}; }

bool JUCE_CALLTYPE Process::openEmailWithAttachments (const String&, const String&, const String&,
                                                      const StringArray&)
{
    return false;
}

class WebInputStream::Pimpl
{
public:
    Pimpl (WebInputStream&, const URL&, bool) {}

    void withExtraHeaders (const String&) {}
    void withCustomRequestCommand (const String&) {}
    void withConnectionTimeout (int) {}
    void withNumRedirectsToFollow (int) {}
    StringPairArray getRequestHeaders() const { return {}; }
    StringPairArray getResponseHeaders() const { return {}; }
    int getStatusCode() const { return 0; }
    bool connect (WebInputStream::Listener*) { return false; }
    void cancel() {}
    bool isError() const { return true; }
    bool isExhausted() const { return true; }
    int64 getPosition() const { return 0; }
    int64 getTotalLength() const { return -1; }
    int read (void*, int) { return -1; }
    bool setPosition (int64) { return false; }
};

std::unique_ptr<URL::DownloadTask> URL::downloadToFile (const File&, const DownloadTaskOptions&)
{
    return nullptr;
}

} // namespace juce
