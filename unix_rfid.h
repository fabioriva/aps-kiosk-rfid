#pragma once

class UnixRfid {
public:
    ~UnixRfid();
    bool listen(const char* path);
    bool ready();
    bool sendTag(const char* tag);

private:
    void disconnect();

    int listener = -1;
    int client = -1;
    int lock = -1;
    const char* socketPath = nullptr;
};
