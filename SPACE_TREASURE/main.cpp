#define NOMINMAX

#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <map>
#include <algorithm>
#include <utility>
#include <cstdlib>
#include <ctime>
#include <cstddef>
#include <cmath>
#include <cstdio>
#include <cctype>

#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// ============================================================
// 1. 구조체 및 게임 상태
// ============================================================

struct Vertex
{
    float x, y, z;
    float r, g, b;
};

struct AsteroidInstance
{
    glm::vec3 position;
    glm::vec3 rotationAxis;
    float scale;
    float rotationSpeed;
    float rotationPhase;
};

struct EnergyCore
{
    glm::vec3 position;
    bool collected;
    float rotationSpeed;
    float rotationPhase;
    int points;
    glm::vec3 color;
    float renderScale;
};

struct MeteorInstance
{
    glm::vec3 position;
    glm::vec3 velocity;
    float scale;
    float rotationSpeed;
    float rotationPhase;
};

enum class GameState
{
    MAIN_MENU,
    GUIDE,
    LEADERBOARD,
    NICKNAME,
    PLAYING,
    PAUSED,
    GAME_OVER
};

GameState gameState = GameState::MAIN_MENU;

// 현재 플레이어 닉네임
std::string playerNickname;

// 새 게임 시작 시 입력할 닉네임
std::string nicknameInput;

bool nicknameError = false;

// 키 입력 요청
bool enterRequested = false;
bool pauseRequested = false;
bool restartRequested = false;
bool backRequested = false;

bool menuUpRequested = false;
bool menuDownRequested = false;

// 메뉴 선택
int menuSelection = 0;
int gameOverSelection = 0;

// 마우스 입력
bool previousMouseDown = false;

// 사운드 설정 (M 키로 켜기/끄기)
bool soundEnabled = true;
bool soundToggleRequested = false;
bool backgroundMusicOpened = false;

// ============================================================
// 2. 키보드 입력 콜백
// ============================================================

void key_callback(
    GLFWwindow* window,
    int key,
    int scancode,
    int action,
    int mods)
{
    (void)window;
    (void)scancode;
    (void)mods;

    if (action != GLFW_PRESS)
        return;

    if (key == GLFW_KEY_ENTER)
        enterRequested = true;

    if (key == GLFW_KEY_UP)
        menuUpRequested = true;

    if (key == GLFW_KEY_DOWN)
        menuDownRequested = true;

    if (key == GLFW_KEY_P)
        pauseRequested = true;

    if (key == GLFW_KEY_R)
        restartRequested = true;

    if (key == GLFW_KEY_ESCAPE)
        backRequested = true;

    // M 키: 배경음악 및 효과음 켜기/끄기
    if (key == GLFW_KEY_M && gameState != GameState::NICKNAME)
        soundToggleRequested = true;

    // 닉네임 삭제
    if (gameState == GameState::NICKNAME &&
        key == GLFW_KEY_BACKSPACE)
    {
        if (!nicknameInput.empty())
        {
            nicknameInput.pop_back();
            nicknameError = false;
        }
    }
}

// ============================================================
// 3. 닉네임 문자 입력 콜백
// ============================================================

void character_callback(
    GLFWwindow* window,
    unsigned int codepoint)
{
    (void)window;

    if (gameState != GameState::NICKNAME)
        return;

    // 영문과 숫자만 허용
    if (codepoint > 127)
        return;

    char ch = static_cast<char>(codepoint);

    if (std::isalnum(
        static_cast<unsigned char>(ch)))
    {
        ch = static_cast<char>(
            std::toupper(
                static_cast<unsigned char>(ch)
            )
            );

        if (nicknameInput.size() < 12)
        {
            nicknameInput.push_back(ch);
            nicknameError = false;
        }
    }
}

// ============================================================
// 4. 창 크기 변경
// ============================================================

void framebuffer_size_callback(
    GLFWwindow* window,
    int width,
    int height)
{
    (void)window;

    glViewport(0, 0, width, height);
}

// ============================================================
// 5. 공통 함수
// ============================================================

float randomRange(float minValue, float maxValue)
{
    float value =
        static_cast<float>(std::rand()) /
        static_cast<float>(RAND_MAX);

    return minValue +
        value * (maxValue - minValue);
}

// ============================================================
// Windows 기본 오디오 기능 (winmm)
// 배경음악은 MCI, 짧은 효과음은 PlaySound로 재생
// ============================================================

bool startBackgroundMusic(const std::string& filePath)
{
    std::string openCommand =
        "open \"" + filePath + "\" type waveaudio alias spaceTreasureBGM";

    MCIERROR error = mciSendStringA(
        openCommand.c_str(), nullptr, 0, nullptr
    );

    if (error != 0)
    {
        char errorMessage[256] = {};
        mciGetErrorStringA(error, errorMessage,
            static_cast<UINT>(sizeof(errorMessage)));

        std::cout << "[AUDIO] BGM open failed: "
            << errorMessage << std::endl;
        return false;
    }

    backgroundMusicOpened = true;

    mciSendStringA(
        "setaudio spaceTreasureBGM volume to 450",
        nullptr, 0, nullptr
    );

    error = mciSendStringA(
        "play spaceTreasureBGM repeat",
        nullptr, 0, nullptr
    );

    if (error != 0)
    {
        char errorMessage[256] = {};
        mciGetErrorStringA(error, errorMessage,
            static_cast<UINT>(sizeof(errorMessage)));

        std::cout << "[AUDIO] BGM play failed: "
            << errorMessage << std::endl;

        mciSendStringA("close spaceTreasureBGM", nullptr, 0, nullptr);
        backgroundMusicOpened = false;
        return false;
    }

    std::cout << "[AUDIO] Background music started." << std::endl;
    return true;
}

void updateBackgroundMusicVolume()
{
    if (!backgroundMusicOpened)
        return;

    const char* volume = soundEnabled ? "450" : "0";
    std::string command =
        std::string("setaudio spaceTreasureBGM volume to ") + volume;

    mciSendStringA(command.c_str(), nullptr, 0, nullptr);

    if (!soundEnabled)
        PlaySoundA(nullptr, nullptr, 0);
}

void playSoundEffect(const char* filePath)
{
    if (!soundEnabled || filePath == nullptr)
        return;

    // WAV PCM 효과음. 배경음악(MCI)은 계속 재생됨.
    PlaySoundA(
        filePath,
        nullptr,
        SND_FILENAME | SND_ASYNC | SND_NODEFAULT
    );
}

void stopAudio()
{
    // 현재 재생 중인 효과음 정지
    PlaySoundA(nullptr, nullptr, 0);

    if (backgroundMusicOpened)
    {
        mciSendStringA("stop spaceTreasureBGM", nullptr, 0, nullptr);
        mciSendStringA("close spaceTreasureBGM", nullptr, 0, nullptr);
        backgroundMusicOpened = false;
    }
}

void addTriangle(
    std::vector<Vertex>& vertices,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    const glm::vec3& color)
{
    vertices.push_back({
        a.x, a.y, a.z,
        color.r, color.g, color.b
        });

    vertices.push_back({
        b.x, b.y, b.z,
        color.r, color.g, color.b
        });

    vertices.push_back({
        c.x, c.y, c.z,
        color.r, color.g, color.b
        });
}

// 가상 조명 계산
void addLitTriangle(
    std::vector<Vertex>& vertices,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    const glm::vec3& baseColor,
    const glm::vec3& lightDirection,
    float variation = 1.0f)
{
    glm::vec3 normal =
        glm::cross(b - a, c - a);

    glm::vec3 center =
        (a + b + c) / 3.0f;

    if (glm::dot(normal, center) < 0.0f)
        normal = -normal;

    if (glm::length(normal) < 0.0001f)
    {
        normal = glm::vec3(
            0.0f, 1.0f, 0.0f
        );
    }
    else
    {
        normal = glm::normalize(normal);
    }

    float diffuse = glm::max(
        glm::dot(normal, lightDirection),
        0.0f
    );

    float brightness =
        0.30f + 0.70f * diffuse;

    glm::vec3 color =
        baseColor * brightness * variation;

    addTriangle(
        vertices,
        a,
        b,
        c,
        color
    );
}

// 카메라 방향 계산
void getCameraBasis(
    const glm::vec3& cameraPosition,
    const glm::vec3& cameraTarget,
    glm::vec3& cameraForward,
    glm::vec3& cameraRight,
    glm::vec3& cameraUp)
{
    glm::vec3 worldUp(
        0.0f, 1.0f, 0.0f
    );

    cameraForward =
        glm::normalize(
            cameraTarget - cameraPosition
        );

    cameraRight =
        glm::normalize(
            glm::cross(cameraForward, worldUp)
        );

    cameraUp =
        glm::normalize(
            glm::cross(cameraRight, cameraForward)
        );
}

// ============================================================
// 6. 우주선 방향 벡터
// ============================================================

void getShipBasis(
    float yaw,
    float pitch,
    glm::vec3& forward,
    glm::vec3& right,
    glm::vec3& up)
{
    forward = glm::vec3(
        sin(yaw) * cos(pitch),
        sin(pitch),
        -cos(yaw) * cos(pitch)
    );

    forward = glm::normalize(forward);

    glm::vec3 worldUp(
        0.0f, 1.0f, 0.0f
    );

    right = glm::normalize(
        glm::cross(forward, worldUp)
    );

    up = glm::normalize(
        glm::cross(right, forward)
    );
}

// ============================================================
// 7. 우주선 이동 및 방향 회전
// ============================================================

void processInput(
    GLFWwindow* window,
    glm::vec3& playerPosition,
    float deltaTime,
    float& playerYaw,
    float& playerPitch)
{
    const float moveSpeed = 4.0f;
    const float boostSpeed = 8.0f;
    const float turnSpeed = 1.8f;

    // 좌우 회전
    if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
        playerYaw -= turnSpeed * deltaTime;

    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
        playerYaw += turnSpeed * deltaTime;

    // 상하 회전
    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
        playerPitch += turnSpeed * deltaTime;

    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
        playerPitch -= turnSpeed * deltaTime;

    playerPitch = glm::clamp(
        playerPitch,
        -0.85f,
        0.85f
    );

    // 우주선 방향 벡터
    glm::vec3 forward;
    glm::vec3 right;
    glm::vec3 up;

    getShipBasis(
        playerYaw,
        playerPitch,
        forward,
        right,
        up
    );

    // WASD 이동
    glm::vec3 movement(0.0f);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        movement += forward;

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        movement -= forward;

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        movement -= right;

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        movement += right;

    if (glm::length(movement) > 0.0f)
        movement = glm::normalize(movement);

    // Shift 부스터
    float currentSpeed = moveSpeed;

    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
        glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS)
    {
        currentSpeed = boostSpeed;
    }

    playerPosition +=
        movement * currentSpeed * deltaTime;

    // 확장된 우주 공간 이동 범위
    playerPosition.x = glm::clamp(
        playerPosition.x,
        -40.0f,
        40.0f
    );

    playerPosition.y = glm::clamp(
        playerPosition.y,
        -25.0f,
        25.0f
    );

    playerPosition.z = glm::clamp(
        playerPosition.z,
        -160.0f,
        15.0f
    );
}

// ============================================================
// 8. 2D 사각형 생성
// ============================================================

void addRectangle(
    std::vector<Vertex>& vertices,
    float x,
    float topY,
    float width,
    float height,
    const glm::vec3& color)
{
    glm::vec3 topLeft(
        x, topY, 0.0f
    );

    glm::vec3 topRight(
        x + width, topY, 0.0f
    );

    glm::vec3 bottomLeft(
        x, topY - height, 0.0f
    );

    glm::vec3 bottomRight(
        x + width,
        topY - height,
        0.0f
    );

    addTriangle(
        vertices,
        topLeft,
        bottomLeft,
        bottomRight,
        color
    );

    addTriangle(
        vertices,
        topLeft,
        bottomRight,
        topRight,
        color
    );
}

// ============================================================
// 9. 비트맵 글꼴
// ============================================================

const unsigned char* getGlyphRows(char c)
{
    static const unsigned char blank[7] =
    { 0,0,0,0,0,0,0 };

    static const unsigned char A[7] =
    { 0x0E,0x11,0x11,0x1F,0x11,0x11,0x11 };

    static const unsigned char B[7] =
    { 0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E };

    static const unsigned char C[7] =
    { 0x0E,0x11,0x10,0x10,0x10,0x11,0x0E };

    static const unsigned char D[7] =
    { 0x1E,0x11,0x11,0x11,0x11,0x11,0x1E };

    static const unsigned char E[7] =
    { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F };

    static const unsigned char F[7] =
    { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x10 };

    static const unsigned char G[7] =
    { 0x0E,0x11,0x10,0x17,0x11,0x11,0x0E };

    static const unsigned char H[7] =
    { 0x11,0x11,0x11,0x1F,0x11,0x11,0x11 };

    static const unsigned char I[7] =
    { 0x0E,0x04,0x04,0x04,0x04,0x04,0x0E };

    static const unsigned char J[7] =
    { 0x07,0x02,0x02,0x02,0x12,0x12,0x0C };

    static const unsigned char K[7] =
    { 0x11,0x12,0x14,0x18,0x14,0x12,0x11 };

    static const unsigned char L[7] =
    { 0x10,0x10,0x10,0x10,0x10,0x10,0x1F };

    static const unsigned char M[7] =
    { 0x11,0x1B,0x15,0x15,0x11,0x11,0x11 };

    static const unsigned char N[7] =
    { 0x11,0x19,0x15,0x13,0x11,0x11,0x11 };

    static const unsigned char O[7] =
    { 0x0E,0x11,0x11,0x11,0x11,0x11,0x0E };

    static const unsigned char P[7] =
    { 0x1E,0x11,0x11,0x1E,0x10,0x10,0x10 };

    static const unsigned char Q[7] =
    { 0x0E,0x11,0x11,0x11,0x15,0x12,0x0D };

    static const unsigned char R[7] =
    { 0x1E,0x11,0x11,0x1E,0x14,0x12,0x11 };

    static const unsigned char S[7] =
    { 0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E };

    static const unsigned char T[7] =
    { 0x1F,0x04,0x04,0x04,0x04,0x04,0x04 };

    static const unsigned char U[7] =
    { 0x11,0x11,0x11,0x11,0x11,0x11,0x0E };

    static const unsigned char V[7] =
    { 0x11,0x11,0x11,0x11,0x11,0x0A,0x04 };

    static const unsigned char W[7] =
    { 0x11,0x11,0x11,0x15,0x15,0x15,0x0A };

    static const unsigned char X[7] =
    { 0x11,0x11,0x0A,0x04,0x0A,0x11,0x11 };

    static const unsigned char Y[7] =
    { 0x11,0x11,0x0A,0x04,0x04,0x04,0x04 };

    static const unsigned char Z[7] =
    { 0x1F,0x01,0x02,0x04,0x08,0x10,0x1F };

    static const unsigned char D0[7] =
    { 0x0E,0x11,0x13,0x15,0x19,0x11,0x0E };

    static const unsigned char D1[7] =
    { 0x04,0x0C,0x04,0x04,0x04,0x04,0x0E };

    static const unsigned char D2[7] =
    { 0x0E,0x11,0x01,0x02,0x04,0x08,0x1F };

    static const unsigned char D3[7] =
    { 0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E };

    static const unsigned char D4[7] =
    { 0x02,0x06,0x0A,0x12,0x1F,0x02,0x02 };

    static const unsigned char D5[7] =
    { 0x1F,0x10,0x10,0x1E,0x01,0x01,0x1E };

    static const unsigned char D6[7] =
    { 0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E };

    static const unsigned char D7[7] =
    { 0x1F,0x01,0x02,0x04,0x08,0x08,0x08 };

    static const unsigned char D8[7] =
    { 0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E };

    static const unsigned char D9[7] =
    { 0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E };

    switch (c)
    {
    case 'A': return A;
    case 'B': return B;
    case 'C': return C;
    case 'D': return D;
    case 'E': return E;
    case 'F': return F;
    case 'G': return G;
    case 'H': return H;
    case 'I': return I;
    case 'J': return J;
    case 'K': return K;
    case 'L': return L;
    case 'M': return M;
    case 'N': return N;
    case 'O': return O;
    case 'P': return P;
    case 'Q': return Q;
    case 'R': return R;
    case 'S': return S;
    case 'T': return T;
    case 'U': return U;
    case 'V': return V;
    case 'W': return W;
    case 'X': return X;
    case 'Y': return Y;
    case 'Z': return Z;

    case ' ': return blank;

    case '0': return D0;
    case '1': return D1;
    case '2': return D2;
    case '3': return D3;
    case '4': return D4;
    case '5': return D5;
    case '6': return D6;
    case '7': return D7;
    case '8': return D8;
    case '9': return D9;

    default: return blank;
    }
}

// ============================================================
// 10. 글자 출력
// ============================================================

void addText(
    std::vector<Vertex>& vertices,
    const char* text,
    float x,
    float topY,
    float pixelSize,
    const glm::vec3& color)
{
    float cursorX = x;

    for (const char* p = text; *p != '\0'; ++p)
    {
        const unsigned char* rows =
            getGlyphRows(*p);

        for (int row = 0; row < 7; row++)
        {
            for (int col = 0; col < 5; col++)
            {
                if (rows[row] & (1u << (4 - col)))
                {
                    addRectangle(
                        vertices,
                        cursorX + col * pixelSize,
                        topY - row * pixelSize,
                        pixelSize * 0.85f,
                        pixelSize * 0.85f,
                        color
                    );
                }
            }
        }

        cursorX += pixelSize * 6.0f;
    }
}

// 가운데 정렬 글자
void addCenteredText(
    std::vector<Vertex>& vertices,
    const std::string& text,
    float topY,
    float pixelSize,
    const glm::vec3& color)
{
    float textWidth =
        static_cast<float>(text.size()) *
        pixelSize * 6.0f;

    float startX = -textWidth / 2.0f;

    addText(
        vertices,
        text.c_str(),
        startX,
        topY,
        pixelSize,
        color
    );
}

// ============================================================
// 11. 닉네임 통일 및 점수판 파일 불러오기
// ============================================================

std::string normalizeNickname(const std::string& nickname)
{
    std::string normalized;
    normalized.reserve(nickname.size());

    for (unsigned char ch : nickname)
    {
        if (std::isalnum(ch))
        {
            normalized.push_back(
                static_cast<char>(std::toupper(ch))
            );
        }
    }

    return normalized;
}

void loadLeaderboard(
    std::map<std::string, int>& scores)
{
    scores.clear();

    std::ifstream file("leaderboard.txt");

    if (!file.is_open())
        return;

    std::string nickname;
    int totalScore = 0;

    while (file >> nickname >> totalScore)
    {
        std::string normalized = normalizeNickname(nickname);

        if (!normalized.empty() && totalScore >= 0)
        {
            // 과거 파일에 동일 닉네임이 여러 줄 있어도 한 명으로 합산
            // 대소문자만 다른 닉네임도 같은 사용자로 처리
            scores[normalized] += totalScore;
        }
    }

    file.close();
}

// ============================================================
// 12. 점수판 파일 저장하기
// ============================================================

void saveLeaderboard(
    const std::map<std::string, int>& scores)
{
    std::ofstream file(
        "leaderboard.txt",
        std::ios::out | std::ios::trunc
    );

    if (!file.is_open())
    {
        std::cout
            << "LEADERBOARD SAVE FAILED!"
            << std::endl;

        return;
    }

    std::vector<std::pair<std::string, int>> ranking(
        scores.begin(),
        scores.end()
    );

    std::sort(
        ranking.begin(),
        ranking.end(),
        [](const std::pair<std::string, int>& a,
            const std::pair<std::string, int>& b)
        {
            if (a.second != b.second)
                return a.second > b.second;

            return a.first < b.first;
        }
    );

    for (const auto& entry : ranking)
    {
        file << entry.first
            << " "
            << entry.second
            << '\n';
    }

    file.close();

    std::cout << "LEADERBOARD SAVED!" << std::endl;
}

// ============================================================
// 13. 점수판 정렬
// ============================================================

std::vector<std::pair<std::string, int>>
getSortedLeaderboard(
    const std::map<std::string, int>& scores)
{
    std::vector<std::pair<std::string, int>> ranking(
        scores.begin(),
        scores.end()
    );

    std::sort(
        ranking.begin(),
        ranking.end(),
        [](const std::pair<std::string, int>& a,
            const std::pair<std::string, int>& b)
        {
            if (a.second != b.second)
                return a.second > b.second;

            return a.first < b.first;
        }
    );

    return ranking;
}

// ============================================================
// 14. 한국어 게임 가이드 텍스처
// ============================================================

void drawKoreanLine(
    HDC dc,
    HFONT font,
    COLORREF color,
    const wchar_t* text,
    int y)
{
    HGDIOBJ oldFont = SelectObject(dc, font);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);

    RECT rect =
    {
        65,
        y,
        1135,
        y + 55
    };

    DrawTextW(
        dc,
        text,
        -1,
        &rect,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE
    );

    SelectObject(dc, oldFont);
}

GLuint createKoreanGuideTexture()
{
    const int width = 1200;
    const int height = 760;

    HDC screenDC = GetDC(nullptr);

    if (!screenDC)
        return 0;

    HDC memoryDC = CreateCompatibleDC(screenDC);

    if (!memoryDC)
    {
        ReleaseDC(nullptr, screenDC);
        return 0;
    }

    BITMAPINFO bitmapInfo = {};

    bitmapInfo.bmiHeader.biSize =
        sizeof(BITMAPINFOHEADER);

    bitmapInfo.bmiHeader.biWidth = width;
    bitmapInfo.bmiHeader.biHeight = -height;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    void* pixels = nullptr;

    HBITMAP bitmap = CreateDIBSection(
        screenDC,
        &bitmapInfo,
        DIB_RGB_COLORS,
        &pixels,
        nullptr,
        0
    );

    if (!bitmap || !pixels)
    {
        if (bitmap)
            DeleteObject(bitmap);

        DeleteDC(memoryDC);
        ReleaseDC(nullptr, screenDC);

        return 0;
    }

    HGDIOBJ oldBitmap =
        SelectObject(memoryDC, bitmap);

    // 배경
    HBRUSH background = CreateSolidBrush(
        RGB(5, 12, 35)
    );

    RECT fullRect =
    {
        0, 0, width, height
    };

    FillRect(
        memoryDC,
        &fullRect,
        background
    );

    DeleteObject(background);

    // 테두리
    HPEN pen = CreatePen(
        PS_SOLID,
        5,
        RGB(0, 190, 255)
    );

    HGDIOBJ oldPen =
        SelectObject(memoryDC, pen);

    HGDIOBJ oldBrush =
        SelectObject(
            memoryDC,
            GetStockObject(NULL_BRUSH)
        );

    Rectangle(
        memoryDC,
        10,
        10,
        width - 10,
        height - 10
    );

    SelectObject(memoryDC, oldPen);
    SelectObject(memoryDC, oldBrush);

    DeleteObject(pen);

    // 제목 글꼴
    HFONT titleFont = CreateFontW(
        -46,
        0, 0, 0,
        FW_BOLD,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        L"Malgun Gothic"
    );

    // 본문 글꼴
    HFONT bodyFont = CreateFontW(
        -28,
        0, 0, 0,
        FW_NORMAL,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        L"Malgun Gothic"
    );

    drawKoreanLine(
        memoryDC,
        titleFont,
        RGB(0, 220, 255),
        L"SPACE TREASURE - 게임 방법",
        55
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(255, 220, 80),
        L"목표: 제한 시간 동안 운석을 피하고 에너지 코어를 수집하세요.",
        145
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(240, 245, 255),
        L"W / S : 우주선이 바라보는 방향으로 전진 및 후진",
        205
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(240, 245, 255),
        L"A / D : 우주선 기준 좌우 이동",
        265
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(240, 245, 255),
        L"방향키 : 우주선의 기수 방향 회전",
        325
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(240, 245, 255),
        L"SHIFT : 부스터를 사용하여 이동 속도 증가",
        385
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(240, 245, 255),
        L"P : 일시정지 및 게임 재개",
        445
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(240, 245, 255),
        L"ESC : 메인 메뉴로 이동하고 현재 게임 상태 보존",
        505
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(80, 230, 255),
        L"일반 코어 +100점 / 블루 코어 +250점 / 골드 코어 +500점",
        565
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(255, 150, 140),
        L"운석 충돌 시 HP 감소. HP 또는 시간이 0이면 게임 종료",
        625
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(80, 230, 255),
        L"M : 배경음악 및 효과음 켜기 / 끄기",
        655
    );

    drawKoreanLine(
        memoryDC,
        bodyFont,
        RGB(255, 220, 80),
        L"ENTER 또는 ESC를 눌러 이전 메뉴로 이동",
        690
    );

    // DIB의 알파 채널 설정
    DWORD* data = static_cast<DWORD*>(pixels);

    for (int i = 0; i < width * height; i++)
    {
        data[i] |= 0xFF000000;
    }

    // OpenGL 텍스처 생성
    GLuint texture = 0;

    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_CLAMP_TO_EDGE
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_CLAMP_TO_EDGE
    );

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA,
        width,
        height,
        0,
        GL_BGRA,
        GL_UNSIGNED_BYTE,
        pixels
    );

    glBindTexture(GL_TEXTURE_2D, 0);

    SelectObject(memoryDC, oldBitmap);

    DeleteObject(titleFont);
    DeleteObject(bodyFont);
    DeleteObject(bitmap);

    DeleteDC(memoryDC);
    ReleaseDC(nullptr, screenDC);

    return texture;
}

// ============================================================
// 15. 우주선 메시
// ============================================================

void createSpaceshipMesh(std::vector<Vertex>& vertices)
{
    glm::vec3 nose(0.0f, 0.08f, -1.45f);

    glm::vec3 frontL(-0.32f, 0.06f, -0.55f);
    glm::vec3 frontR(0.32f, 0.06f, -0.55f);

    glm::vec3 midL(-0.25f, 0.10f, 0.30f);
    glm::vec3 midR(0.25f, 0.10f, 0.30f);

    glm::vec3 rearL(-0.27f, 0.06f, 0.82f);
    glm::vec3 rearR(0.27f, 0.06f, 0.82f);

    glm::vec3 ridge(0.0f, 0.32f, 0.0f);
    glm::vec3 tail(0.0f, 0.12f, 1.15f);

    glm::vec3 bottomNose(0.0f, -0.13f, -1.0f);
    glm::vec3 bottomBack(0.0f, -0.16f, 0.75f);

    glm::vec3 silver(0.65f, 0.78f, 0.95f);
    glm::vec3 lightBlue(0.35f, 0.65f, 1.0f);
    glm::vec3 darkBlue(0.10f, 0.25f, 0.55f);

    addTriangle(vertices, nose, frontL, ridge, silver);
    addTriangle(vertices, nose, ridge, frontR, silver);

    addTriangle(vertices, frontL, midL, ridge, lightBlue);
    addTriangle(vertices, frontR, ridge, midR, lightBlue);

    addTriangle(vertices, midL, rearL, ridge, silver);
    addTriangle(vertices, midR, ridge, rearR, silver);

    addTriangle(vertices, rearL, tail, ridge, lightBlue);
    addTriangle(vertices, rearR, ridge, tail, lightBlue);

    addTriangle(vertices, nose, bottomNose, frontL, darkBlue);
    addTriangle(vertices, nose, frontR, bottomNose, darkBlue);

    addTriangle(vertices, frontL, bottomBack, midL, darkBlue);
    addTriangle(vertices, frontL, bottomNose, bottomBack, darkBlue);

    addTriangle(vertices, frontR, midR, bottomBack, darkBlue);
    addTriangle(vertices, frontR, bottomBack, bottomNose, darkBlue);

    addTriangle(vertices, midL, bottomBack, rearL, darkBlue);
    addTriangle(vertices, midR, rearR, bottomBack, darkBlue);

    addTriangle(vertices, rearL, bottomBack, tail, darkBlue);
    addTriangle(vertices, rearR, tail, bottomBack, darkBlue);

    // 좌우 날개
    glm::vec3 leftRoot1(-0.20f, 0.04f, -0.05f);
    glm::vec3 leftTip(-1.15f, 0.02f, 0.48f);
    glm::vec3 leftOuter(-0.95f, 0.02f, 1.08f);
    glm::vec3 leftRoot2(-0.25f, 0.04f, 0.78f);

    glm::vec3 rightRoot1(0.20f, 0.04f, -0.05f);
    glm::vec3 rightTip(1.15f, 0.02f, 0.48f);
    glm::vec3 rightOuter(0.95f, 0.02f, 1.08f);
    glm::vec3 rightRoot2(0.25f, 0.04f, 0.78f);

    glm::vec3 wingColor(0.12f, 0.38f, 0.85f);

    addTriangle(vertices, leftRoot1, leftTip, leftOuter, wingColor);
    addTriangle(vertices, leftRoot1, leftOuter, leftRoot2, wingColor);

    addTriangle(vertices, rightRoot1, rightOuter, rightTip, wingColor);
    addTriangle(vertices, rightRoot1, rightRoot2, rightOuter, wingColor);

    // 조종석
    glm::vec3 cockpitFront(0.0f, 0.40f, -0.45f);
    glm::vec3 cockpitLeft(-0.14f, 0.23f, -0.05f);
    glm::vec3 cockpitRight(0.14f, 0.23f, -0.05f);
    glm::vec3 cockpitBack(0.0f, 0.25f, 0.23f);

    glm::vec3 glassColor(0.0f, 0.85f, 1.0f);

    addTriangle(
        vertices,
        cockpitFront,
        cockpitLeft,
        cockpitRight,
        glassColor
    );

    addTriangle(
        vertices,
        cockpitLeft,
        cockpitBack,
        cockpitRight,
        glassColor
    );

    // 엔진
    glm::vec3 engineColor(0.05f, 0.35f, 1.0f);

    addTriangle(
        vertices,
        glm::vec3(-0.18f, 0.02f, 0.85f),
        glm::vec3(-0.08f, 0.02f, 0.85f),
        glm::vec3(-0.13f, 0.0f, 1.38f),
        engineColor
    );

    addTriangle(
        vertices,
        glm::vec3(0.08f, 0.02f, 0.85f),
        glm::vec3(0.18f, 0.02f, 0.85f),
        glm::vec3(0.13f, 0.0f, 1.38f),
        engineColor
    );
}

// ============================================================
// 16. 확장된 별 생성
// ============================================================

void createStarField(
    std::vector<Vertex>& stars,
    int count)
{
    for (int i = 0; i < count; i++)
    {
        glm::vec3 position(
            randomRange(-80.0f, 80.0f),
            randomRange(-50.0f, 50.0f),
            randomRange(-220.0f, 40.0f)
        );

        float brightness =
            randomRange(0.60f, 1.0f);

        float r =
            brightness * randomRange(0.78f, 1.0f);

        float g =
            brightness * randomRange(0.86f, 1.0f);

        float b = brightness;

        stars.push_back({
            position.x,
            position.y,
            position.z,
            r, g, b
            });
    }
}

// ============================================================
// 17. 구체 생성
// ============================================================

void createSphereMesh(
    std::vector<Vertex>& vertices,
    const glm::vec3& baseColor,
    int stacks,
    int sectors)
{
    const float PI = 3.14159265359f;

    glm::vec3 lightDirection =
        glm::normalize(
            glm::vec3(-0.5f, 0.8f, 0.6f)
        );

    std::vector<glm::vec3> points(
        (stacks + 1) * (sectors + 1)
    );

    for (int i = 0; i <= stacks; i++)
    {
        float lat =
            -PI / 2.0f + PI * i / stacks;

        for (int j = 0; j <= sectors; j++)
        {
            float lon =
                2.0f * PI * j / sectors;

            glm::vec3 point(
                cos(lat) * cos(lon),
                sin(lat),
                cos(lat) * sin(lon)
            );

            points[
                i * (sectors + 1) + j
            ] = point;
        }
    }

    for (int i = 0; i < stacks; i++)
    {
        float latitude =
            -PI / 2.0f +
            PI * (i + 0.5f) / stacks;

        float band =
            0.90f +
            0.10f * cos(latitude * 8.0f);

        for (int j = 0; j < sectors; j++)
        {
            glm::vec3 p1 =
                points[i * (sectors + 1) + j];

            glm::vec3 p2 =
                points[(i + 1) * (sectors + 1) + j];

            glm::vec3 p3 =
                points[(i + 1) * (sectors + 1) + j + 1];

            glm::vec3 p4 =
                points[i * (sectors + 1) + j + 1];

            glm::vec3 color =
                baseColor * band;

            addLitTriangle(
                vertices,
                p1, p2, p3,
                color,
                lightDirection
            );

            addLitTriangle(
                vertices,
                p1, p3, p4,
                color,
                lightDirection
            );
        }
    }
}

// ============================================================
// 18. 소행성 메시
// ============================================================

void createAsteroidMesh(
    std::vector<Vertex>& vertices)
{
    const int stacks = 8;
    const int sectors = 12;

    const float PI = 3.14159265359f;

    glm::vec3 baseColor(
        0.48f, 0.40f, 0.31f
    );

    glm::vec3 lightDirection =
        glm::normalize(
            glm::vec3(-0.5f, 0.8f, 0.6f)
        );

    std::vector<glm::vec3> points(
        (stacks + 1) * (sectors + 1)
    );

    for (int i = 0; i <= stacks; i++)
    {
        float lat =
            -PI / 2.0f + PI * i / stacks;

        for (int j = 0; j <= sectors; j++)
        {
            float lon =
                2.0f * PI * j / sectors;

            float irregular =
                0.12f * sin(lat * 5.0f + lon * 3.0f)
                * cos(lon * 2.5f)
                + 0.07f * cos(lat * 7.0f - lon * 5.0f)
                + 0.04f * sin(lon * 9.0f + lat * 3.0f);

            float radius = 1.0f + irregular;

            glm::vec3 point(
                cos(lat) * cos(lon),
                sin(lat),
                cos(lat) * sin(lon)
            );

            points[
                i * (sectors + 1) + j
            ] = point * radius;
        }
    }

    for (int i = 0; i < stacks; i++)
    {
        for (int j = 0; j < sectors; j++)
        {
            glm::vec3 p1 =
                points[i * (sectors + 1) + j];

            glm::vec3 p2 =
                points[(i + 1) * (sectors + 1) + j];

            glm::vec3 p3 =
                points[(i + 1) * (sectors + 1) + j + 1];

            glm::vec3 p4 =
                points[i * (sectors + 1) + j + 1];

            float variation =
                randomRange(0.85f, 1.05f);

            addLitTriangle(
                vertices,
                p1, p2, p3,
                baseColor,
                lightDirection,
                variation
            );

            variation =
                randomRange(0.85f, 1.05f);

            addLitTriangle(
                vertices,
                p1, p3, p4,
                baseColor,
                lightDirection,
                variation
            );
        }
    }
}

// ============================================================
// 19. 셰이더 컴파일
// ============================================================

GLuint compileShader(
    GLenum type,
    const char* source)
{
    GLuint shader = glCreateShader(type);

    glShaderSource(
        shader,
        1,
        &source,
        nullptr
    );

    glCompileShader(shader);

    GLint success = GL_FALSE;
    char infoLog[512] = {};

    glGetShaderiv(
        shader,
        GL_COMPILE_STATUS,
        &success
    );

    if (!success)
    {
        glGetShaderInfoLog(
            shader,
            512,
            nullptr,
            infoLog
        );

        std::cout
            << "Shader Compilation Error:\n"
            << infoLog << std::endl;

        glDeleteShader(shader);

        return 0;
    }

    return shader;
}

// ============================================================
// 20. 3D 셰이더 프로그램
// ============================================================

GLuint createShaderProgram()
{
    const char* vertexShaderSource = R"(
        #version 330 core

        layout(location = 0) in vec3 aPos;
        layout(location = 1) in vec3 aColor;

        out vec3 vertexColor;

        uniform mat4 model;
        uniform mat4 view;
        uniform mat4 projection;

        void main()
        {
            gl_Position =
                projection *
                view *
                model *
                vec4(aPos, 1.0);

            vertexColor = aColor;
            gl_PointSize = 3.0;
        }
    )";

    const char* fragmentShaderSource = R"(
        #version 330 core

        in vec3 vertexColor;

        out vec4 FragColor;

        uniform vec3 objectTint;

        void main()
        {
            FragColor = vec4(
                vertexColor * objectTint,
                1.0
            );
        }
    )";

    GLuint vertexShader =
        compileShader(
            GL_VERTEX_SHADER,
            vertexShaderSource
        );

    if (!vertexShader)
        return 0;

    GLuint fragmentShader =
        compileShader(
            GL_FRAGMENT_SHADER,
            fragmentShaderSource
        );

    if (!fragmentShader)
    {
        glDeleteShader(vertexShader);
        return 0;
    }

    GLuint program = glCreateProgram();

    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);

    glLinkProgram(program);

    GLint success = GL_FALSE;
    char infoLog[512] = {};

    glGetProgramiv(
        program,
        GL_LINK_STATUS,
        &success
    );

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    if (!success)
    {
        glGetProgramInfoLog(
            program,
            512,
            nullptr,
            infoLog
        );

        std::cout
            << "Program Linking Error:\n"
            << infoLog << std::endl;

        glDeleteProgram(program);

        return 0;
    }

    return program;
}

// ============================================================
// 21. 한국어 가이드 텍스처 셰이더
// ============================================================

GLuint createGuideTextureProgram()
{
    const char* vertexSource = R"(
        #version 330 core

        layout(location = 0) in vec2 aPos;
        layout(location = 1) in vec2 aUV;

        out vec2 TexCoord;

        void main()
        {
            gl_Position = vec4(aPos, 0.0, 1.0);
            TexCoord = aUV;
        }
    )";

    const char* fragmentSource = R"(
        #version 330 core

        in vec2 TexCoord;

        out vec4 FragColor;

        uniform sampler2D guideTexture;

        void main()
        {
            FragColor = texture(
                guideTexture,
                TexCoord
            );
        }
    )";

    GLuint vertexShader =
        compileShader(
            GL_VERTEX_SHADER,
            vertexSource
        );

    GLuint fragmentShader =
        compileShader(
            GL_FRAGMENT_SHADER,
            fragmentSource
        );

    if (!vertexShader || !fragmentShader)
    {
        if (vertexShader)
            glDeleteShader(vertexShader);

        if (fragmentShader)
            glDeleteShader(fragmentShader);

        return 0;
    }

    GLuint program = glCreateProgram();

    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);

    glLinkProgram(program);

    GLint success = GL_FALSE;

    glGetProgramiv(
        program,
        GL_LINK_STATUS,
        &success
    );

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    if (!success)
    {
        glDeleteProgram(program);
        return 0;
    }

    return program;
}

// ============================================================
// 22. VAO / VBO 생성
// ============================================================

void createVertexBuffers(
    const std::vector<Vertex>& vertices,
    GLuint& VAO,
    GLuint& VBO)
{
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(
            vertices.size() * sizeof(Vertex)
            ),
        vertices.data(),
        GL_STATIC_DRAW
    );

    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        sizeof(Vertex),
        reinterpret_cast<void*>(
            offsetof(Vertex, x)
            )
    );

    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1,
        3,
        GL_FLOAT,
        GL_FALSE,
        sizeof(Vertex),
        reinterpret_cast<void*>(
            offsetof(Vertex, r)
            )
    );

    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

// ============================================================
// 23. HUD VAO / VBO
// ============================================================

void createHudBuffers(
    GLuint& VAO,
    GLuint& VBO)
{
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(Vertex) * 30000,
        nullptr,
        GL_DYNAMIC_DRAW
    );

    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        sizeof(Vertex),
        reinterpret_cast<void*>(
            offsetof(Vertex, x)
            )
    );

    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1,
        3,
        GL_FLOAT,
        GL_FALSE,
        sizeof(Vertex),
        reinterpret_cast<void*>(
            offsetof(Vertex, r)
            )
    );

    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// ============================================================
// 24. 한국어 가이드 텍스처 쿼드
// ============================================================

void createGuideQuad(
    GLuint& VAO,
    GLuint& VBO)
{
    float vertices[] =
    {
        // 위치          텍스처 좌표
        -0.78f,  0.86f,  0.0f, 0.0f,
        -0.78f, -0.86f,  0.0f, 1.0f,
         0.78f,  0.86f,  1.0f, 0.0f,
         0.78f, -0.86f,  1.0f, 1.0f
    };

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(vertices),
        vertices,
        GL_STATIC_DRAW
    );

    glVertexAttribPointer(
        0,
        2,
        GL_FLOAT,
        GL_FALSE,
        4 * sizeof(float),
        reinterpret_cast<void*>(0)
    );

    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1,
        2,
        GL_FLOAT,
        GL_FALSE,
        4 * sizeof(float),
        reinterpret_cast<void*>(
            2 * sizeof(float)
            )
    );

    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// ============================================================
// 25. HUD 렌더링
// ============================================================

void renderHUD(
    GLuint shaderProgram,
    GLuint hudVAO,
    GLuint hudVBO,
    GLint modelLoc,
    GLint viewLoc,
    GLint projectionLoc,
    const std::vector<Vertex>& hudVertices)
{
    glDisable(GL_DEPTH_TEST);

    glUseProgram(shaderProgram);

    glm::mat4 identity(1.0f);

    glUniformMatrix4fv(
        modelLoc,
        1,
        GL_FALSE,
        glm::value_ptr(identity)
    );

    glUniformMatrix4fv(
        viewLoc,
        1,
        GL_FALSE,
        glm::value_ptr(identity)
    );

    glUniformMatrix4fv(
        projectionLoc,
        1,
        GL_FALSE,
        glm::value_ptr(identity)
    );

    glUniform3f(
        glGetUniformLocation(
            shaderProgram,
            "objectTint"
        ),
        1.0f, 1.0f, 1.0f
    );

    glBindVertexArray(hudVAO);
    glBindBuffer(GL_ARRAY_BUFFER, hudVBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(
            hudVertices.size() * sizeof(Vertex)
            ),
        hudVertices.data(),
        GL_DYNAMIC_DRAW
    );

    glDrawArrays(
        GL_TRIANGLES,
        0,
        static_cast<GLsizei>(
            hudVertices.size()
            )
    );

    glBindVertexArray(0);

    glEnable(GL_DEPTH_TEST);
}

// ============================================================
// 26. 한국어 가이드 텍스처 렌더링
// ============================================================

void renderGuideTexture(
    GLuint program,
    GLuint VAO,
    GLuint texture)
{
    if (!program || !VAO || !texture)
        return;

    glDisable(GL_DEPTH_TEST);

    glUseProgram(program);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);

    glUniform1i(
        glGetUniformLocation(
            program,
            "guideTexture"
        ),
        0
    );

    glBindVertexArray(VAO);

    glDrawArrays(
        GL_TRIANGLE_STRIP,
        0,
        4
    );

    glBindVertexArray(0);

    glEnable(GL_DEPTH_TEST);
}

// ============================================================
// 27. 메인 함수
// ============================================================

int main()
{
    std::srand(
        static_cast<unsigned int>(
            std::time(nullptr)
            )
    );

    // --------------------------------------------------------
    // GLFW 초기화
    // --------------------------------------------------------

    if (!glfwInit())
    {
        std::cout
            << "GLFW initialization failed!"
            << std::endl;

        return -1;
    }

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MAJOR,
        3
    );

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MINOR,
        3
    );

    glfwWindowHint(
        GLFW_OPENGL_PROFILE,
        GLFW_OPENGL_CORE_PROFILE
    );

    const int windowWidth = 1280;
    const int windowHeight = 720;

    const float aspectRatio =
        static_cast<float>(windowWidth) /
        static_cast<float>(windowHeight);

    GLFWwindow* window = glfwCreateWindow(
        windowWidth,
        windowHeight,
        "SPACE TREASURE",
        nullptr,
        nullptr
    );

    if (!window)
    {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    // 키보드 및 문자 입력 콜백
    glfwSetKeyCallback(
        window,
        key_callback
    );

    glfwSetCharCallback(
        window,
        character_callback
    );

    // GLAD 초기화
    if (!gladLoadGLLoader(
        reinterpret_cast<GLADloadproc>(
            glfwGetProcAddress
            )))
    {
        std::cout
            << "GLAD initialization failed!"
            << std::endl;

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    glViewport(
        0,
        0,
        windowWidth,
        windowHeight
    );

    glfwSetFramebufferSizeCallback(
        window,
        framebuffer_size_callback
    );

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_PROGRAM_POINT_SIZE);

    // ========================================================
    // 28. 셰이더 생성
    // ========================================================

    GLuint shaderProgram =
        createShaderProgram();

    if (!shaderProgram)
    {
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    GLuint guideProgram =
        createGuideTextureProgram();

    GLuint guideTexture =
        createKoreanGuideTexture();

    GLuint guideVAO = 0;
    GLuint guideVBO = 0;

    createGuideQuad(
        guideVAO,
        guideVBO
    );

    // ========================================================
    // 29. 카메라 설정
    // ========================================================

    const glm::vec3 initialCameraPosition(
        0.0f, 2.6f, 4.8f
    );

    const glm::vec3 initialCameraTarget(
        0.0f, 0.0f, 0.0f
    );

    glm::vec3 cameraPosition =
        initialCameraPosition;

    glm::vec3 cameraTarget =
        initialCameraTarget;

    glm::vec3 cameraForward;
    glm::vec3 cameraRight;
    glm::vec3 cameraUp;

    getCameraBasis(
        initialCameraPosition,
        initialCameraTarget,
        cameraForward,
        cameraRight,
        cameraUp
    );

    const glm::vec3 worldUp(
        0.0f, 1.0f, 0.0f
    );

    const float cameraFollowDistance = 4.8f;
    const float cameraFollowHeight = 2.6f;
    const float cameraFollowSpeed = 7.0f;

    glm::mat4 projection = glm::perspective(
        glm::radians(45.0f),
        aspectRatio,
        0.1f,
        250.0f
    );

    // ========================================================
    // 30. 우주선 생성
    // ========================================================

    std::vector<Vertex> spaceshipVertices;

    createSpaceshipMesh(
        spaceshipVertices
    );

    GLuint spaceshipVAO = 0;
    GLuint spaceshipVBO = 0;

    createVertexBuffers(
        spaceshipVertices,
        spaceshipVAO,
        spaceshipVBO
    );

    glm::mat4 spaceshipRotation(1.0f);

    spaceshipRotation = glm::rotate(
        spaceshipRotation,
        glm::radians(-12.0f),
        glm::vec3(0.0f, 1.0f, 0.0f)
    );

    // ========================================================
    // 31. 별 1200개 생성
    // ========================================================

    std::vector<Vertex> stars;

    createStarField(
        stars,
        1200
    );

    GLuint starVAO = 0;
    GLuint starVBO = 0;

    createVertexBuffers(
        stars,
        starVAO,
        starVBO
    );

    // ========================================================
    // 32. 행성 생성
    // ========================================================

    std::vector<Vertex> planetVertices;

    createSphereMesh(
        planetVertices,
        glm::vec3(0.12f, 0.35f, 0.85f),
        32,
        40
    );

    GLuint planetVAO = 0;
    GLuint planetVBO = 0;

    createVertexBuffers(
        planetVertices,
        planetVAO,
        planetVBO
    );

    glm::vec3 planetPosition =
        initialCameraPosition
        + cameraForward * 32.0f
        + cameraRight * 8.0f
        + cameraUp * 2.5f;

    // ========================================================
    // 33. 위성 생성
    // ========================================================

    std::vector<Vertex> satelliteVertices;

    createSphereMesh(
        satelliteVertices,
        glm::vec3(0.65f, 0.68f, 0.72f),
        16,
        20
    );

    GLuint satelliteVAO = 0;
    GLuint satelliteVBO = 0;

    createVertexBuffers(
        satelliteVertices,
        satelliteVAO,
        satelliteVBO
    );

    // ========================================================
    // 34. 소행성 메시
    // ========================================================

    std::vector<Vertex> asteroidVertices;

    createAsteroidMesh(
        asteroidVertices
    );

    GLuint asteroidVAO = 0;
    GLuint asteroidVBO = 0;

    createVertexBuffers(
        asteroidVertices,
        asteroidVAO,
        asteroidVBO
    );

    // ========================================================
    // 35. 소행성 20개 배치
    // ========================================================

    AsteroidInstance asteroidLayout[] =
    {
        {{-6.5f,  1.8f, 12.0f}, {0.3f, 1.0f, 0.2f}, 0.55f, 0.3f, 0.0f},
        {{-5.0f, -2.0f, 14.0f}, {1.0f, 0.4f, 0.2f}, 0.45f, 0.5f, 1.0f},
        {{-3.8f,  2.5f, 11.0f}, {0.2f, 0.5f, 1.0f}, 0.65f, 0.2f, 2.0f},
        {{ 4.2f,  2.5f, 13.0f}, {0.5f, 1.0f, 0.2f}, 0.60f, 0.4f, 3.0f},
        {{ 6.0f, -2.0f, 15.0f}, {0.8f, 0.5f, 0.3f}, 0.55f, 0.3f, 4.0f},
        {{ 7.0f,  1.0f, 11.0f}, {0.3f, 0.7f, 0.9f}, 0.70f, 0.5f, 5.0f},
        {{-7.5f, -1.0f, 16.0f}, {0.8f, 0.2f, 0.5f}, 0.50f, 0.2f, 6.0f},
        {{ 3.5f, -2.5f, 10.0f}, {0.5f, 0.3f, 0.8f}, 0.40f, 0.6f, 2.0f},
        {{-2.8f, -3.0f, 15.0f}, {0.2f, 0.6f, 0.5f}, 0.45f, 0.4f, 1.5f},
        {{ 5.0f,  3.5f, 16.0f}, {0.8f, 0.6f, 0.2f}, 0.60f, 0.3f, 3.5f},
        {{-6.0f,  3.5f, 17.0f}, {0.4f, 0.6f, 0.8f}, 0.50f, 0.5f, 2.5f},
        {{ 2.0f, -4.0f, 17.0f}, {0.6f, 0.4f, 0.3f}, 0.65f, 0.2f, 4.5f},

        // 확장 지역
        {{-12.0f,  4.0f, 25.0f}, {0.5f, 1.0f, 0.2f}, 0.75f, 0.3f, 1.0f},
        {{ 13.0f, -4.0f, 28.0f}, {1.0f, 0.4f, 0.5f}, 0.65f, 0.4f, 2.0f},
        {{ -9.0f,  8.0f, 32.0f}, {0.2f, 0.8f, 1.0f}, 0.85f, 0.2f, 3.0f},
        {{ 16.0f,  5.0f, 35.0f}, {0.8f, 0.3f, 0.6f}, 0.70f, 0.5f, 4.0f},
        {{-17.0f, -7.0f, 40.0f}, {0.3f, 0.5f, 1.0f}, 0.90f, 0.3f, 5.0f},
        {{  8.0f, 10.0f, 45.0f}, {0.7f, 0.9f, 0.3f}, 0.75f, 0.4f, 6.0f},
        {{-14.0f,  2.0f, 50.0f}, {0.4f, 0.8f, 0.6f}, 0.80f, 0.3f, 1.5f},
        {{ 18.0f, -8.0f, 55.0f}, {0.9f, 0.5f, 0.2f}, 0.95f, 0.5f, 2.5f}
    };

    std::vector<AsteroidInstance> asteroids;

    for (const AsteroidInstance& asteroid : asteroidLayout)
    {
        AsteroidInstance instance = asteroid;

        instance.position =
            initialCameraPosition
            + cameraForward * asteroid.position.z
            + cameraRight * asteroid.position.x
            + cameraUp * asteroid.position.y;

        instance.rotationAxis =
            glm::normalize(instance.rotationAxis);

        asteroids.push_back(instance);
    }

    // ========================================================
    // 36. 에너지 코어 12개
    // ========================================================

    std::vector<Vertex> energyCoreVertices;

    // 흰색 기본 메시를 만들고 각 코어의 색상은 tint로 적용
    createSphereMesh(
        energyCoreVertices,
        glm::vec3(1.0f),
        12,
        16
    );

    GLuint energyCoreVAO = 0;
    GLuint energyCoreVBO = 0;

    createVertexBuffers(
        energyCoreVertices,
        energyCoreVAO,
        energyCoreVBO
    );

    std::vector<EnergyCore> energyCores =
    {
        // 일반 코어 100점
        {{-4.0f,  0.0f, -12.0f}, false, 1.2f, 0.0f, 100, {0.0f, 0.85f, 1.0f}, 0.45f},
        {{ 3.0f,  0.0f, -20.0f}, false, 1.5f, 1.0f, 100, {0.0f, 0.85f, 1.0f}, 0.45f},
        {{-2.0f,  2.0f, -30.0f}, false, 1.3f, 2.0f, 100, {0.0f, 0.85f, 1.0f}, 0.45f},
        {{ 5.0f, -2.0f, -40.0f}, false, 1.7f, 3.0f, 100, {0.0f, 0.85f, 1.0f}, 0.45f},
        {{ 0.0f,  0.0f, -50.0f}, false, 1.4f, 4.0f, 100, {0.0f, 0.85f, 1.0f}, 0.45f},

        // 블루 코어 250점
        {{-12.0f,  3.0f, -60.0f}, false, 1.3f, 5.0f, 250, {0.1f, 0.3f, 1.0f}, 0.55f},
        {{ 12.0f, -4.0f, -70.0f}, false, 1.6f, 6.0f, 250, {0.1f, 0.3f, 1.0f}, 0.55f},
        {{-18.0f,  7.0f, -85.0f}, false, 1.4f, 7.0f, 250, {0.1f, 0.3f, 1.0f}, 0.55f},
        {{ 17.0f,  5.0f, -95.0f}, false, 1.5f, 8.0f, 250, {0.1f, 0.3f, 1.0f}, 0.55f},

        // 골드 코어 500점
        {{  0.0f, -8.0f, -105.0f}, false, 1.7f, 9.0f, 500, {1.0f, 0.75f, 0.05f}, 0.65f},
        {{ 25.0f, 10.0f, -120.0f}, false, 1.5f, 10.0f, 500, {1.0f, 0.75f, 0.05f}, 0.65f},
        {{-28.0f,-12.0f, -140.0f}, false, 1.8f, 11.0f, 500, {1.0f, 0.75f, 0.05f}, 0.65f}
    };

    // ========================================================
    // 37. 이동형 운석 8개
    // ========================================================

    std::vector<MeteorInstance> initialMeteors =
    {
        {{-20.0f,  3.0f, -20.0f}, { 5.0f,  0.0f, -1.0f}, 0.8f, 1.0f, 0.0f},
        {{ 20.0f, -5.0f, -35.0f}, {-6.0f,  0.5f,  0.0f}, 0.9f, 1.2f, 1.0f},
        {{-30.0f, 10.0f, -55.0f}, { 7.0f, -0.4f,  0.5f}, 0.7f, 0.8f, 2.0f},
        {{ 30.0f,  5.0f, -70.0f}, {-5.0f,  0.0f, -0.5f}, 1.0f, 1.4f, 3.0f},
        {{-15.0f,-12.0f, -90.0f}, { 4.0f,  0.8f,  1.0f}, 0.8f, 1.0f, 4.0f},
        {{ 15.0f, 12.0f,-105.0f}, {-6.0f, -0.5f,  0.4f}, 0.9f, 1.3f, 5.0f},
        {{-35.0f,  0.0f,-125.0f}, { 7.0f,  0.3f, -0.3f}, 1.1f, 0.9f, 6.0f},
        {{ 35.0f, -8.0f,-145.0f}, {-7.0f,  0.0f,  0.5f}, 0.9f, 1.1f, 7.0f}
    };

    std::vector<MeteorInstance> meteors =
        initialMeteors;

    // 운석 충돌 대기시간
    float meteorCollisionCooldown = 0.0f;

    const float meteorDamage = 15.0f;

    // ========================================================
    // 38. 게임 변수
    // ========================================================

    int playerHealth = 100;

    const int damagePerCollision = 20;

    float collisionCooldown = 0.0f;
    float hitFlashTimer = 0.0f;

    const float playerCollisionRadius = 1.0f;
    const float collisionCooldownDuration = 0.9f;

    int score = 0;

    const float gameTimeLimit = 120.0f;
    float remainingTime = gameTimeLimit;

    float gameElapsedTime = 0.0f;

    glm::vec3 playerPosition(0.0f);

    float playerYaw = 0.0f;
    float playerPitch = 0.0f;

    std::vector<bool> asteroidWasColliding(
        asteroids.size(),
        false
    );

    // 진행 중인 게임이 존재하는지
    bool hasActiveGame = false;

    // 부스터 효과음 중복 재생 방지
    bool previousBoostPressed = false;

    // 점수 중복 저장 방지
    bool scoreSavedForCurrentGame = false;

    // 점수판
    std::map<std::string, int> leaderboardScores;

    loadLeaderboard(leaderboardScores);

    // ========================================================
    // 39. 카메라 및 HUD
    // ========================================================

    cameraPosition =
        playerPosition
        + worldUp * cameraFollowHeight
        + glm::vec3(0.0f, 0.0f, cameraFollowDistance);

    cameraTarget = playerPosition;

    GLuint hudVAO = 0;
    GLuint hudVBO = 0;

    createHudBuffers(
        hudVAO,
        hudVBO
    );

    GLint modelLoc =
        glGetUniformLocation(
            shaderProgram,
            "model"
        );

    GLint viewLoc =
        glGetUniformLocation(
            shaderProgram,
            "view"
        );

    GLint projectionLoc =
        glGetUniformLocation(
            shaderProgram,
            "projection"
        );

    GLint tintLoc =
        glGetUniformLocation(
            shaderProgram,
            "objectTint"
        );

    float lastFrame =
        static_cast<float>(glfwGetTime());

    // ========================================================
    // 40. 게임 초기화 함수
    // ========================================================

    auto resetGame = [&]()
        {
            playerHealth = 100;

            score = 0;
            remainingTime = gameTimeLimit;
            gameElapsedTime = 0.0f;

            collisionCooldown = 0.0f;
            hitFlashTimer = 0.0f;
            meteorCollisionCooldown = 0.0f;

            playerPosition = glm::vec3(0.0f);

            playerYaw = 0.0f;
            playerPitch = 0.0f;

            // 에너지 코어 초기화
            for (EnergyCore& core : energyCores)
            {
                core.collected = false;
            }

            // 소행성 충돌 상태 초기화
            asteroidWasColliding.assign(
                asteroids.size(),
                false
            );

            // 운석 위치 및 이동 초기화
            meteors = initialMeteors;

            scoreSavedForCurrentGame = false;

            hasActiveGame = true;

            gameState = GameState::PLAYING;

            // 카메라 초기화
            cameraPosition =
                playerPosition
                + worldUp * cameraFollowHeight
                + glm::vec3(0.0f, 0.0f, cameraFollowDistance);

            cameraTarget = playerPosition;

            lastFrame =
                static_cast<float>(glfwGetTime());

            glfwSetWindowTitle(
                window,
                "SPACE TREASURE | HP: 100"
            );

            previousBoostPressed = false;

            playSoundEffect("assets\\game_start.wav");

            std::cout
                << "NEW GAME STARTED!"
                << std::endl;
        };

    // ========================================================
    // 41. 게임 종료 및 점수 저장
    // ========================================================

    auto finishGame = [&]()
        {
            if (gameState == GameState::GAME_OVER)
                return;

            gameState = GameState::GAME_OVER;

            gameOverSelection = 0;

            hasActiveGame = false;

            if (!scoreSavedForCurrentGame)
            {
                playerNickname = normalizeNickname(playerNickname);

                if (!playerNickname.empty())
                {
                    // 같은 닉네임의 기존 누적 점수에 이번 게임 점수 추가
                    leaderboardScores[playerNickname] += score;

                    // 파일에는 닉네임별 한 줄만, 높은 점수 순으로 저장
                    saveLeaderboard(leaderboardScores);

                    std::cout
                        << "PLAYER: "
                        << playerNickname
                        << " | GAME SCORE: "
                        << score
                        << " | TOTAL SCORE: "
                        << leaderboardScores[playerNickname]
                        << std::endl;
                }

                scoreSavedForCurrentGame = true;
            }

            playSoundEffect("assets\\game_over.wav");

            std::cout << "GAME OVER!" << std::endl;
        };

    // ========================================================
    // 42. 사운드 및 초기 메뉴
    // ========================================================

    // WAV PCM 배경음악을 반복 재생한다.
    // 파일이 없더라도 게임 실행에는 영향을 주지 않는다.
    startBackgroundMusic("assets\\space_bgm.wav");

    menuSelection = 0;

    glfwSetWindowTitle(
        window,
        "SPACE TREASURE | MAIN MENU"
    );

    std::cout << "SPACE TREASURE READY!" << std::endl;
    std::cout << "UP/DOWN: Menu selection" << std::endl;
    std::cout << "ENTER: Choose" << std::endl;
    std::cout << "WASD: Move" << std::endl;
    std::cout << "ARROWS: Turn" << std::endl;
    std::cout << "SHIFT: Boost" << std::endl;
    std::cout << "P: Pause" << std::endl;
    std::cout << "ESC: Main menu" << std::endl;

    // ========================================================
    // 43. 게임 메인 루프
    // ========================================================

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        float currentTime =
            static_cast<float>(glfwGetTime());

        float deltaTime =
            currentTime - lastFrame;

        lastFrame = currentTime;

        if (deltaTime > 0.05f)
            deltaTime = 0.05f;

        if (deltaTime < 0.0f)
            deltaTime = 0.0f;

        // M 키로 배경음악과 효과음을 함께 음소거/해제
        if (soundToggleRequested)
        {
            soundToggleRequested = false;
            soundEnabled = !soundEnabled;
            updateBackgroundMusicVolume();

            std::cout << "SOUND: "
                << (soundEnabled ? "ON" : "OFF")
                << std::endl;
        }

        // ====================================================
        // 43-1. 마우스 클릭 처리
        // ====================================================

        bool mouseDown =
            glfwGetMouseButton(
                window,
                GLFW_MOUSE_BUTTON_LEFT
            ) == GLFW_PRESS;

        if (mouseDown && !previousMouseDown)
        {
            double mouseX, mouseY;

            glfwGetCursorPos(
                window,
                &mouseX,
                &mouseY
            );

            int width, height;

            glfwGetWindowSize(
                window,
                &width,
                &height
            );

            if (width > 0 && height > 0)
            {
                float ndcX =
                    static_cast<float>(
                        mouseX / width * 2.0 - 1.0
                        );

                float ndcY =
                    static_cast<float>(
                        1.0 - mouseY / height * 2.0
                        );

                // 메인 메뉴 클릭
                if (gameState == GameState::MAIN_MENU)
                {
                    int menuCount =
                        hasActiveGame ? 5 : 4;

                    for (int i = 0; i < menuCount; i++)
                    {
                        float topY = 0.30f - i * 0.20f;

                        if (ndcX >= -0.46f &&
                            ndcX <= 0.46f &&
                            ndcY <= topY &&
                            ndcY >= topY - 0.14f)
                        {
                            menuSelection = i;
                            enterRequested = true;
                            break;
                        }
                    }
                }

                // 닉네임 입력 화면
                else if (gameState == GameState::NICKNAME)
                {
                    if (ndcX >= -0.46f &&
                        ndcX <= 0.46f &&
                        ndcY <= -0.30f &&
                        ndcY >= -0.47f)
                    {
                        enterRequested = true;
                    }
                }

                // 게임 오버 버튼
                else if (gameState == GameState::GAME_OVER)
                {
                    for (int i = 0; i < 3; i++)
                    {
                        float topY =
                            -0.28f - i * 0.18f;

                        if (ndcX >= -0.46f &&
                            ndcX <= 0.46f &&
                            ndcY <= topY &&
                            ndcY >= topY - 0.13f)
                        {
                            gameOverSelection = i;
                            enterRequested = true;
                            break;
                        }
                    }
                }
            }
        }

        previousMouseDown = mouseDown;

        // ====================================================
        // 43-2. ESC 처리
        // ====================================================

        if (backRequested)
        {
            backRequested = false;

            // 게임 도중 ESC:
            // 게임 상태를 보존하고 메인 메뉴로 이동
            if (gameState == GameState::PLAYING ||
                gameState == GameState::PAUSED)
            {
                hasActiveGame = true;

                gameState = GameState::MAIN_MENU;

                menuSelection = 0;

                lastFrame =
                    static_cast<float>(glfwGetTime());

                std::cout
                    << "RETURN TO MAIN MENU"
                    << std::endl;
            }
            else if (gameState == GameState::GUIDE ||
                gameState == GameState::LEADERBOARD ||
                gameState == GameState::NICKNAME)
            {
                gameState = GameState::MAIN_MENU;

                nicknameInput.clear();
                nicknameError = false;

                menuSelection = 0;
            }
            else if (gameState == GameState::GAME_OVER)
            {
                gameState = GameState::MAIN_MENU;

                hasActiveGame = false;

                menuSelection = 0;
            }

            // MAIN_MENU에서 ESC는 종료하지 않음
            // QUIT 버튼을 선택해야 종료
        }

        // ====================================================
        // 43-3. 메뉴 선택
        // ====================================================

        if (gameState == GameState::MAIN_MENU)
        {
            int menuCount =
                hasActiveGame ? 5 : 4;

            if (menuUpRequested)
            {
                menuSelection =
                    (menuSelection - 1 + menuCount)
                    % menuCount;
            }

            if (menuDownRequested)
            {
                menuSelection =
                    (menuSelection + 1)
                    % menuCount;
            }
        }

        if (gameState == GameState::GAME_OVER)
        {
            if (menuUpRequested)
            {
                gameOverSelection =
                    (gameOverSelection + 2) % 3;
            }

            if (menuDownRequested)
            {
                gameOverSelection =
                    (gameOverSelection + 1) % 3;
            }
        }

        menuUpRequested = false;
        menuDownRequested = false;

        // ====================================================
        // 43-4. ENTER 메뉴 처리
        // ====================================================

        if (enterRequested)
        {
            enterRequested = false;

            // -----------------------------------------------
            // 메인 메뉴
            // -----------------------------------------------

            if (gameState == GameState::MAIN_MENU)
            {
                if (hasActiveGame)
                {
                    if (menuSelection == 0)
                    {
                        // CONTINUE
                        gameState = GameState::PLAYING;

                        lastFrame =
                            static_cast<float>(glfwGetTime());

                        glfwSetWindowTitle(
                            window,
                            "SPACE TREASURE | CONTINUE"
                        );
                    }
                    else if (menuSelection == 1)
                    {
                        // NEW GAME
                        nicknameInput.clear();
                        nicknameError = false;

                        gameState = GameState::NICKNAME;
                    }
                    else if (menuSelection == 2)
                    {
                        // GAME GUIDE
                        gameState = GameState::GUIDE;
                    }
                    else if (menuSelection == 3)
                    {
                        // LEADERBOARD
                        loadLeaderboard(leaderboardScores);

                        gameState = GameState::LEADERBOARD;
                    }
                    else if (menuSelection == 4)
                    {
                        // QUIT
                        glfwSetWindowShouldClose(
                            window,
                            true
                        );
                    }
                }
                else
                {
                    if (menuSelection == 0)
                    {
                        // START GAME
                        nicknameInput.clear();
                        nicknameError = false;

                        gameState = GameState::NICKNAME;
                    }
                    else if (menuSelection == 1)
                    {
                        // GAME GUIDE
                        gameState = GameState::GUIDE;
                    }
                    else if (menuSelection == 2)
                    {
                        // LEADERBOARD
                        loadLeaderboard(leaderboardScores);

                        gameState = GameState::LEADERBOARD;
                    }
                    else if (menuSelection == 3)
                    {
                        // QUIT
                        glfwSetWindowShouldClose(
                            window,
                            true
                        );
                    }
                }
            }

            // -----------------------------------------------
            // 닉네임 입력
            // -----------------------------------------------

            else if (gameState == GameState::NICKNAME)
            {
                if (nicknameInput.empty())
                {
                    nicknameError = true;
                }
                else
                {
                    playerNickname = nicknameInput;

                    nicknameInput.clear();
                    nicknameError = false;

                    resetGame();
                }
            }

            // -----------------------------------------------
            // 게임 설명
            // -----------------------------------------------

            else if (gameState == GameState::GUIDE)
            {
                gameState = GameState::MAIN_MENU;

                menuSelection = 0;
            }

            // -----------------------------------------------
            // 점수판
            // -----------------------------------------------

            else if (gameState == GameState::LEADERBOARD)
            {
                gameState = GameState::MAIN_MENU;

                menuSelection = 0;
            }

            // -----------------------------------------------
            // 게임 오버 메뉴
            // -----------------------------------------------

            else if (gameState == GameState::GAME_OVER)
            {
                if (gameOverSelection == 0)
                {
                    // PLAY AGAIN
                    resetGame();
                }
                else if (gameOverSelection == 1)
                {
                    // MAIN MENU
                    gameState = GameState::MAIN_MENU;

                    hasActiveGame = false;

                    menuSelection = 0;
                }
                else if (gameOverSelection == 2)
                {
                    // QUIT
                    glfwSetWindowShouldClose(
                        window,
                        true
                    );
                }
            }
        }

        // ====================================================
        // 43-5. 일시정지 및 재개
        // ====================================================

        if (pauseRequested)
        {
            pauseRequested = false;

            if (gameState == GameState::PLAYING)
            {
                gameState = GameState::PAUSED;

                std::cout
                    << "GAME PAUSED!"
                    << std::endl;
            }
            else if (gameState == GameState::PAUSED)
            {
                gameState = GameState::PLAYING;

                lastFrame =
                    static_cast<float>(glfwGetTime());

                std::cout
                    << "GAME RESUMED!"
                    << std::endl;
            }
        }

        // ====================================================
        // 43-6. R 게임 오버 재시작
        // ====================================================

        if (restartRequested)
        {
            restartRequested = false;

            if (gameState == GameState::GAME_OVER)
            {
                resetGame();
            }
        }

        // ====================================================
        // 43-7. 게임 진행 중 업데이트
        // ====================================================

        if (gameState == GameState::PLAYING)
        {
            gameElapsedTime += deltaTime;

            // 충돌 대기시간
            if (collisionCooldown > 0.0f)
            {
                collisionCooldown -= deltaTime;

                if (collisionCooldown < 0.0f)
                    collisionCooldown = 0.0f;
            }

            if (meteorCollisionCooldown > 0.0f)
            {
                meteorCollisionCooldown -= deltaTime;

                if (meteorCollisionCooldown < 0.0f)
                    meteorCollisionCooldown = 0.0f;
            }

            // 피격 효과 시간
            if (hitFlashTimer > 0.0f)
            {
                hitFlashTimer -= deltaTime;

                if (hitFlashTimer < 0.0f)
                    hitFlashTimer = 0.0f;
            }

            // 제한 시간
            remainingTime -= deltaTime;

            if (remainingTime <= 0.0f)
            {
                remainingTime = 0.0f;
                finishGame();
            }
        }

        // ====================================================
        // 43-8. 우주선 이동
        // ====================================================

        bool boostPressedNow =
            gameState == GameState::PLAYING &&
            (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);

        if (boostPressedNow && !previousBoostPressed)
            playSoundEffect("assets\\boost.wav");

        previousBoostPressed = boostPressedNow;

        if (gameState == GameState::PLAYING)
        {
            processInput(
                window,
                playerPosition,
                deltaTime,
                playerYaw,
                playerPitch
            );
        }

        // ====================================================
        // 43-9. 이동형 운석 업데이트
        // ====================================================

        if (gameState == GameState::PLAYING)
        {
            for (MeteorInstance& meteor : meteors)
            {
                meteor.position +=
                    meteor.velocity * deltaTime;

                // 플레이어와 너무 멀어지면
                // 플레이어 주변의 먼 곳으로 재배치
                float distanceFromPlayer =
                    glm::length(
                        meteor.position - playerPosition
                    );

                if (distanceFromPlayer > 160.0f)
                {
                    meteor.position =
                        playerPosition
                        + glm::vec3(
                            randomRange(-30.0f, 30.0f),
                            randomRange(-18.0f, 18.0f),
                            -randomRange(25.0f, 100.0f)
                        );

                    meteor.velocity = glm::vec3(
                        randomRange(-7.0f, 7.0f),
                        randomRange(-1.5f, 1.5f),
                        randomRange(-1.5f, 1.5f)
                    );
                }
            }
        }

        // ====================================================
        // 43-10. 소행성 충돌
        // ====================================================

        if (gameState == GameState::PLAYING)
        {
            std::vector<bool> asteroidCollidingNow(
                asteroids.size(),
                false
            );

            bool damageAppliedThisFrame = false;

            for (size_t i = 0; i < asteroids.size(); i++)
            {
                float distance = glm::length(
                    playerPosition - asteroids[i].position
                );

                float asteroidCollisionRadius =
                    asteroids[i].scale * 0.85f;

                float collisionDistance =
                    playerCollisionRadius +
                    asteroidCollisionRadius;

                if (distance < collisionDistance)
                {
                    asteroidCollidingNow[i] = true;

                    if (!asteroidWasColliding[i] &&
                        collisionCooldown <= 0.0f &&
                        !damageAppliedThisFrame)
                    {
                        playerHealth -= damagePerCollision;

                        playerHealth = std::max(
                            0,
                            playerHealth
                        );

                        collisionCooldown =
                            collisionCooldownDuration;

                        hitFlashTimer = 0.60f;
                        playSoundEffect("assets\\collision.wav");

                        damageAppliedThisFrame = true;

                        std::cout
                            << "ASTEROID COLLISION! HP: "
                            << playerHealth
                            << std::endl;

                        if (playerHealth <= 0)
                        {
                            finishGame();
                            break;
                        }
                    }
                }
            }

            asteroidWasColliding.swap(
                asteroidCollidingNow
            );
        }

        // ====================================================
        // 43-11. 이동형 운석 충돌
        // ====================================================

        if (gameState == GameState::PLAYING &&
            meteorCollisionCooldown <= 0.0f)
        {
            for (const MeteorInstance& meteor : meteors)
            {
                float distance = glm::length(
                    playerPosition - meteor.position
                );

                float collisionDistance =
                    playerCollisionRadius +
                    meteor.scale * 0.85f;

                if (distance < collisionDistance)
                {
                    playerHealth -= 15;

                    playerHealth = std::max(
                        0,
                        playerHealth
                    );

                    meteorCollisionCooldown = 1.2f;

                    hitFlashTimer = 0.60f;
                    playSoundEffect("assets\\collision.wav");

                    std::cout
                        << "MOVING METEOR COLLISION! HP: "
                        << playerHealth
                        << std::endl;

                    if (playerHealth <= 0)
                    {
                        finishGame();
                    }

                    break;
                }
            }
        }

        // ====================================================
        // 43-12. 에너지 코어 수집
        // ====================================================

        if (gameState == GameState::PLAYING)
        {
            for (EnergyCore& core : energyCores)
            {
                if (core.collected)
                    continue;

                float distance = glm::length(
                    playerPosition - core.position
                );

                if (distance <
                    0.95f + core.renderScale)
                {
                    core.collected = true;

                    score += core.points;
                    playSoundEffect("assets\\collect.wav");

                    std::cout
                        << "BONUS CORE COLLECTED! +"
                        << core.points
                        << " SCORE: "
                        << score
                        << std::endl;
                }
            }
        }

        // ====================================================
        // 43-13. 3인칭 카메라 추적
        // ====================================================

        glm::vec3 shipForward;
        glm::vec3 shipRight;
        glm::vec3 shipUp;

        getShipBasis(
            playerYaw,
            playerPitch,
            shipForward,
            shipRight,
            shipUp
        );

        glm::vec3 desiredCameraPosition =
            playerPosition
            - shipForward * cameraFollowDistance
            + worldUp * cameraFollowHeight;

        glm::vec3 desiredCameraTarget =
            playerPosition
            + shipForward * 1.2f;

        if (gameState == GameState::PLAYING)
        {
            float followFactor =
                1.0f - std::exp(
                    -cameraFollowSpeed * deltaTime
                );

            cameraPosition = glm::mix(
                cameraPosition,
                desiredCameraPosition,
                followFactor
            );

            cameraTarget = glm::mix(
                cameraTarget,
                desiredCameraTarget,
                followFactor
            );
        }

        glm::mat4 view = glm::lookAt(
            cameraPosition,
            cameraTarget,
            worldUp
        );

        // ====================================================
        // 43-14. 화면 초기화
        // ====================================================

        glEnable(GL_DEPTH_TEST);

        glClearColor(
            0.01f,
            0.02f,
            0.08f,
            1.0f
        );

        glClear(
            GL_COLOR_BUFFER_BIT |
            GL_DEPTH_BUFFER_BIT
        );

        glUseProgram(shaderProgram);

        glUniformMatrix4fv(
            viewLoc,
            1,
            GL_FALSE,
            glm::value_ptr(view)
        );

        glUniformMatrix4fv(
            projectionLoc,
            1,
            GL_FALSE,
            glm::value_ptr(projection)
        );

        // 기본 tint
        glUniform3f(
            tintLoc,
            1.0f, 1.0f, 1.0f
        );

        float animationTime = gameElapsedTime;

        // ====================================================
        // 43-15. 별 렌더링
        // ====================================================

        glm::mat4 identity(1.0f);

        glUniformMatrix4fv(
            modelLoc,
            1,
            GL_FALSE,
            glm::value_ptr(identity)
        );

        glUniform3f(
            tintLoc,
            1.0f, 1.0f, 1.0f
        );

        glBindVertexArray(starVAO);

        glDrawArrays(
            GL_POINTS,
            0,
            static_cast<GLsizei>(stars.size())
        );

        // ====================================================
        // 43-16. 행성 렌더링
        // ====================================================

        glm::mat4 planetModel(1.0f);

        planetModel = glm::translate(
            planetModel,
            planetPosition
        );

        planetModel = glm::rotate(
            planetModel,
            animationTime * 0.08f,
            worldUp
        );

        planetModel = glm::scale(
            planetModel,
            glm::vec3(1.8f)
        );

        glUniformMatrix4fv(
            modelLoc,
            1,
            GL_FALSE,
            glm::value_ptr(planetModel)
        );

        glUniform3f(
            tintLoc,
            1.0f, 1.0f, 1.0f
        );

        glBindVertexArray(planetVAO);

        glDrawArrays(
            GL_TRIANGLES,
            0,
            static_cast<GLsizei>(
                planetVertices.size()
                )
        );

        // ====================================================
        // 43-17. 위성 공전
        // ====================================================

        float satelliteAngle =
            animationTime * 0.45f;

        glm::vec3 satellitePosition =
            planetPosition
            + cameraRight *
            (cos(satelliteAngle) * 3.5f)
            + cameraUp *
            (sin(satelliteAngle) * 2.3f)
            + cameraForward *
            (sin(satelliteAngle) * 0.8f);

        glm::mat4 satelliteModel(1.0f);

        satelliteModel = glm::translate(
            satelliteModel,
            satellitePosition
        );

        satelliteModel = glm::scale(
            satelliteModel,
            glm::vec3(0.55f)
        );

        glUniformMatrix4fv(
            modelLoc,
            1,
            GL_FALSE,
            glm::value_ptr(satelliteModel)
        );

        glUniform3f(
            tintLoc,
            1.0f, 1.0f, 1.0f
        );

        glBindVertexArray(satelliteVAO);

        glDrawArrays(
            GL_TRIANGLES,
            0,
            static_cast<GLsizei>(
                satelliteVertices.size()
                )
        );

        // ====================================================
        // 43-18. 에너지 코어 렌더링
        // ====================================================

        glBindVertexArray(energyCoreVAO);

        for (const EnergyCore& core : energyCores)
        {
            if (core.collected)
                continue;

            glm::mat4 coreModel(1.0f);

            coreModel = glm::translate(
                coreModel,
                core.position
            );

            float coreAngle =
                core.rotationPhase +
                animationTime * core.rotationSpeed;

            coreModel = glm::rotate(
                coreModel,
                coreAngle,
                worldUp
            );

            coreModel = glm::scale(
                coreModel,
                glm::vec3(core.renderScale)
            );

            glUniformMatrix4fv(
                modelLoc,
                1,
                GL_FALSE,
                glm::value_ptr(coreModel)
            );

            // 코어별 색상
            glUniform3fv(
                tintLoc,
                1,
                glm::value_ptr(core.color)
            );

            glDrawArrays(
                GL_TRIANGLES,
                0,
                static_cast<GLsizei>(
                    energyCoreVertices.size()
                    )
            );
        }

        // 기본 색상 복구
        glUniform3f(
            tintLoc,
            1.0f, 1.0f, 1.0f
        );

        // ====================================================
        // 43-19. 소행성 렌더링
        // ====================================================

        glBindVertexArray(asteroidVAO);

        for (const AsteroidInstance& asteroid : asteroids)
        {
            glm::mat4 asteroidModel(1.0f);

            asteroidModel = glm::translate(
                asteroidModel,
                asteroid.position
            );

            float rotationAngle =
                asteroid.rotationPhase +
                animationTime * asteroid.rotationSpeed;

            asteroidModel = glm::rotate(
                asteroidModel,
                rotationAngle,
                asteroid.rotationAxis
            );

            asteroidModel = glm::scale(
                asteroidModel,
                glm::vec3(asteroid.scale)
            );

            glUniformMatrix4fv(
                modelLoc,
                1,
                GL_FALSE,
                glm::value_ptr(asteroidModel)
            );

            glUniform3f(
                tintLoc,
                1.0f, 1.0f, 1.0f
            );

            glDrawArrays(
                GL_TRIANGLES,
                0,
                static_cast<GLsizei>(
                    asteroidVertices.size()
                    )
            );
        }

        // ====================================================
        // 43-20. 이동형 운석 렌더링
        // ====================================================

        glBindVertexArray(asteroidVAO);

        for (const MeteorInstance& meteor : meteors)
        {
            glm::mat4 meteorModel(1.0f);

            meteorModel = glm::translate(
                meteorModel,
                meteor.position
            );

            float rotationAngle =
                meteor.rotationPhase +
                animationTime * meteor.rotationSpeed;

            meteorModel = glm::rotate(
                meteorModel,
                rotationAngle,
                glm::vec3(0.5f, 1.0f, 0.3f)
            );

            meteorModel = glm::scale(
                meteorModel,
                glm::vec3(meteor.scale)
            );

            glUniformMatrix4fv(
                modelLoc,
                1,
                GL_FALSE,
                glm::value_ptr(meteorModel)
            );

            // 운석은 주황빛으로 구분
            glUniform3f(
                tintLoc,
                1.25f, 0.65f, 0.25f
            );

            glDrawArrays(
                GL_TRIANGLES,
                0,
                static_cast<GLsizei>(
                    asteroidVertices.size()
                    )
            );
        }

        // 기본 색상 복구
        glUniform3f(
            tintLoc,
            1.0f, 1.0f, 1.0f
        );

        // ====================================================
        // 43-21. 우주선 렌더링
        // ====================================================

        if (gameState == GameState::PLAYING ||
            gameState == GameState::PAUSED)
        {
            bool playerVisible = true;

            if (hitFlashTimer > 0.0f)
            {
                int blinkPhase =
                    static_cast<int>(
                        hitFlashTimer / 0.08f
                        );

                playerVisible =
                    (blinkPhase % 2 == 0);
            }

            if (playerVisible)
            {
                glm::mat4 spaceshipModel(1.0f);

                spaceshipModel = glm::translate(
                    spaceshipModel,
                    playerPosition
                );

                glm::mat4 yawRotation = glm::rotate(
                    glm::mat4(1.0f),
                    -playerYaw,
                    worldUp
                );

                glm::mat4 pitchRotation = glm::rotate(
                    glm::mat4(1.0f),
                    playerPitch,
                    glm::vec3(1.0f, 0.0f, 0.0f)
                );

                spaceshipModel =
                    spaceshipModel
                    * yawRotation
                    * pitchRotation
                    * spaceshipRotation;

                glUniformMatrix4fv(
                    modelLoc,
                    1,
                    GL_FALSE,
                    glm::value_ptr(spaceshipModel)
                );

                glUniform3f(
                    tintLoc,
                    1.0f, 1.0f, 1.0f
                );

                glBindVertexArray(spaceshipVAO);

                glDrawArrays(
                    GL_TRIANGLES,
                    0,
                    static_cast<GLsizei>(
                        spaceshipVertices.size()
                        )
                );
            }
        }

        // ====================================================
        // 43-22. HUD 데이터 생성
        // ====================================================

        std::vector<Vertex> hudVertices;

        glm::vec3 white(
            0.95f, 0.97f, 1.0f
        );

        glm::vec3 cyan(
            0.0f, 0.9f, 1.0f
        );

        glm::vec3 yellow(
            1.0f, 0.85f, 0.2f
        );

        glm::vec3 red(
            1.0f, 0.08f, 0.08f
        );

        glm::vec3 selectedColor(
            0.05f, 0.22f, 0.42f
        );

        glm::vec3 normalColor(
            0.04f, 0.07f, 0.15f
        );

        // ====================================================
        // 43-23. 게임 플레이 HUD
        // ====================================================

        if (gameState == GameState::PLAYING ||
            gameState == GameState::PAUSED)
        {
            // HP
            addText(
                hudVertices,
                "HP",
                -0.95f,
                0.98f,
                0.012f,
                white
            );

            // HP 게이지 배경
            addRectangle(
                hudVertices,
                -0.955f,
                0.865f,
                0.43f,
                0.07f,
                glm::vec3(0.12f, 0.13f, 0.17f)
            );

            float healthRatio =
                playerHealth / 100.0f;

            glm::vec3 healthColor;

            if (playerHealth > 60)
            {
                healthColor = glm::vec3(
                    0.12f, 0.85f, 0.28f
                );
            }
            else if (playerHealth > 30)
            {
                healthColor = glm::vec3(
                    1.0f, 0.70f, 0.05f
                );
            }
            else
            {
                healthColor = red;
            }

            addRectangle(
                hudVertices,
                -0.95f,
                0.86f,
                0.42f * healthRatio,
                0.06f,
                healthColor
            );

            // HP 테두리
            glm::vec3 borderColor(
                0.75f, 0.82f, 0.95f
            );

            addRectangle(
                hudVertices,
                -0.96f, 0.875f,
                0.44f, 0.005f,
                borderColor
            );

            addRectangle(
                hudVertices,
                -0.96f, 0.805f,
                0.44f, 0.005f,
                borderColor
            );

            addRectangle(
                hudVertices,
                -0.96f, 0.875f,
                0.005f, 0.075f,
                borderColor
            );

            addRectangle(
                hudVertices,
                -0.525f, 0.875f,
                0.005f, 0.075f,
                borderColor
            );

            // SCORE
            addText(
                hudVertices,
                "SCORE",
                0.62f,
                0.98f,
                0.010f,
                white
            );

            char scoreText[24];

            std::snprintf(
                scoreText,
                sizeof(scoreText),
                "%d",
                score
            );

            addText(
                hudVertices,
                scoreText,
                0.70f,
                0.86f,
                0.014f,
                cyan
            );

            // TIME
            addText(
                hudVertices,
                "TIME",
                0.62f,
                0.72f,
                0.010f,
                white
            );

            char timeText[24];

            std::snprintf(
                timeText,
                sizeof(timeText),
                "%d",
                static_cast<int>(
                    std::ceil(remainingTime)
                    )
            );

            addText(
                hudVertices,
                timeText,
                0.70f,
                0.60f,
                0.014f,
                yellow
            );

            // 닉네임
            addText(
                hudVertices,
                playerNickname.c_str(),
                -0.95f,
                0.70f,
                0.008f,
                cyan
            );

            // 사운드 상태 (M 키로 변경)
            addText(
                hudVertices,
                soundEnabled ? "SOUND ON M" : "SOUND OFF M",
                -0.95f,
                0.57f,
                0.006f,
                soundEnabled ? cyan : yellow
            );

            // 피격 테두리
            if (hitFlashTimer > 0.0f &&
                gameState == GameState::PLAYING)
            {
                addRectangle(
                    hudVertices,
                    -1.0f, 1.0f,
                    2.0f, 0.025f,
                    red
                );

                addRectangle(
                    hudVertices,
                    -1.0f, -0.975f,
                    2.0f, 0.025f,
                    red
                );

                addRectangle(
                    hudVertices,
                    -1.0f, 1.0f,
                    0.025f, 2.0f,
                    red
                );

                addRectangle(
                    hudVertices,
                    0.975f, 1.0f,
                    0.025f, 2.0f,
                    red
                );
            }

            // 일시정지
            if (gameState == GameState::PAUSED)
            {
                addRectangle(
                    hudVertices,
                    -0.55f,
                    0.28f,
                    1.10f,
                    0.55f,
                    glm::vec3(0.04f, 0.08f, 0.18f)
                );

                addCenteredText(
                    hudVertices,
                    "PAUSED",
                    0.13f,
                    0.018f,
                    yellow
                );

                addCenteredText(
                    hudVertices,
                    "PRESS P TO RESUME",
                    -0.03f,
                    0.008f,
                    white
                );

                addCenteredText(
                    hudVertices,
                    "ESC MAIN MENU",
                    -0.14f,
                    0.008f,
                    white
                );
            }
        }

        // ====================================================
        // 43-24. 게임 오버 화면
        // ====================================================

        else if (gameState == GameState::GAME_OVER)
        {
            addRectangle(
                hudVertices,
                -1.0f, 1.0f,
                2.0f, 2.0f,
                glm::vec3(0.01f, 0.005f, 0.025f)
            );

            addRectangle(
                hudVertices,
                -0.70f, 0.82f,
                1.40f, 1.64f,
                glm::vec3(0.14f, 0.025f, 0.055f)
            );

            addCenteredText(
                hudVertices,
                "GAME OVER",
                0.55f,
                0.018f,
                glm::vec3(1.0f, 0.25f, 0.20f)
            );

            addCenteredText(
                hudVertices,
                playerNickname,
                0.35f,
                0.010f,
                cyan
            );

            addCenteredText(
                hudVertices,
                "SCORE",
                0.22f,
                0.012f,
                white
            );

            char finalScoreText[24];

            std::snprintf(
                finalScoreText,
                sizeof(finalScoreText),
                "%d",
                score
            );

            addCenteredText(
                hudVertices,
                finalScoreText,
                0.10f,
                0.014f,
                cyan
            );

            addCenteredText(
                hudVertices,
                "TIME",
                -0.02f,
                0.010f,
                white
            );

            char finalTimeText[24];

            std::snprintf(
                finalTimeText,
                sizeof(finalTimeText),
                "%d",
                static_cast<int>(
                    std::ceil(remainingTime)
                    )
            );

            addCenteredText(
                hudVertices,
                finalTimeText,
                -0.14f,
                0.010f,
                yellow
            );

            // 다시하기
            addRectangle(
                hudVertices,
                -0.42f, -0.28f,
                0.84f, 0.13f,
                gameOverSelection == 0
                ? selectedColor
                : normalColor
            );

            addCenteredText(
                hudVertices,
                "PLAY AGAIN",
                -0.305f,
                0.010f,
                gameOverSelection == 0
                ? yellow
                : white
            );

            // 메인 메뉴
            addRectangle(
                hudVertices,
                -0.42f, -0.46f,
                0.84f, 0.13f,
                gameOverSelection == 1
                ? selectedColor
                : normalColor
            );

            addCenteredText(
                hudVertices,
                "MAIN MENU",
                -0.485f,
                0.010f,
                gameOverSelection == 1
                ? yellow
                : white
            );

            // 종료
            addRectangle(
                hudVertices,
                -0.42f, -0.64f,
                0.84f, 0.13f,
                gameOverSelection == 2
                ? selectedColor
                : normalColor
            );

            addCenteredText(
                hudVertices,
                "QUIT",
                -0.665f,
                0.010f,
                gameOverSelection == 2
                ? yellow
                : white
            );
        }

        // ====================================================
        // 43-25. 한국어 가이드 화면
        // ====================================================

        else if (gameState == GameState::GUIDE)
        {
            // 한국어 안내는 아래에서 텍스처로 출력
        }

        // ====================================================
        // 43-26. 점수판 화면
        // ====================================================

        else if (gameState == GameState::LEADERBOARD)
        {
            addRectangle(
                hudVertices,
                -0.72f, 0.82f,
                1.44f, 1.64f,
                glm::vec3(0.015f, 0.035f, 0.12f)
            );

            addCenteredText(
                hudVertices,
                "LEADERBOARD",
                0.60f,
                0.014f,
                cyan
            );

            addCenteredText(
                hudVertices,
                "TOTAL SCORE",
                0.40f,
                0.009f,
                yellow
            );

            loadLeaderboard(
                leaderboardScores
            );

            auto ranking =
                getSortedLeaderboard(
                    leaderboardScores
                );

            if (ranking.empty())
            {
                addCenteredText(
                    hudVertices,
                    "NO SCORES",
                    0.10f,
                    0.012f,
                    white
                );
            }
            else
            {
                int displayCount =
                    static_cast<int>(
                        std::min<size_t>(
                            ranking.size(),
                            10
                        )
                        );

                for (int i = 0; i < displayCount; i++)
                {
                    std::string line =
                        std::to_string(i + 1)
                        + " "
                        + ranking[i].first
                        + " "
                        + std::to_string(ranking[i].second);

                    addText(
                        hudVertices,
                        line.c_str(),
                        -0.55f,
                        0.23f - i * 0.065f,
                        0.008f,
                        white
                    );
                }
            }

            addCenteredText(
                hudVertices,
                "ESC BACK",
                -0.70f,
                0.009f,
                yellow
            );
        }

        // ====================================================
        // 43-27. 닉네임 입력 화면
        // ====================================================

        else if (gameState == GameState::NICKNAME)
        {
            addRectangle(
                hudVertices,
                -0.72f, 0.65f,
                1.44f, 1.30f,
                glm::vec3(0.015f, 0.035f, 0.12f)
            );

            addCenteredText(
                hudVertices,
                "ENTER NICKNAME",
                0.38f,
                0.012f,
                cyan
            );

            // 입력창
            addRectangle(
                hudVertices,
                -0.48f, 0.12f,
                0.96f, 0.18f,
                glm::vec3(0.04f, 0.08f, 0.18f)
            );

            if (nicknameInput.empty())
            {
                addCenteredText(
                    hudVertices,
                    "PLAYER NAME",
                    0.075f,
                    0.010f,
                    white
                );
            }
            else
            {
                addCenteredText(
                    hudVertices,
                    nicknameInput,
                    0.075f,
                    0.014f,
                    yellow
                );
            }

            if (nicknameError)
            {
                addCenteredText(
                    hudVertices,
                    "ENTER NAME FIRST",
                    -0.15f,
                    0.009f,
                    red
                );
            }

            addRectangle(
                hudVertices,
                -0.42f, -0.30f,
                0.84f, 0.17f,
                selectedColor
            );

            addCenteredText(
                hudVertices,
                "ENTER START",
                -0.325f,
                0.010f,
                yellow
            );

            addCenteredText(
                hudVertices,
                "BACKSPACE DELETE",
                -0.55f,
                0.008f,
                white
            );

            addCenteredText(
                hudVertices,
                "ESC BACK",
                -0.66f,
                0.008f,
                white
            );
        }

        // ====================================================
        // 43-28. 메인 메뉴
        // ====================================================

        else if (gameState == GameState::MAIN_MENU)
        {
            addRectangle(
                hudVertices,
                -0.78f, 0.84f,
                1.56f, 1.68f,
                glm::vec3(0.015f, 0.035f, 0.12f)
            );

            // 테두리
            addRectangle(
                hudVertices,
                -0.78f, 0.84f,
                1.56f, 0.008f,
                glm::vec3(0.0f, 0.65f, 1.0f)
            );

            addRectangle(
                hudVertices,
                -0.78f, -0.832f,
                1.56f, 0.008f,
                glm::vec3(0.0f, 0.65f, 1.0f)
            );

            addCenteredText(
                hudVertices,
                "SPACE TREASURE",
                0.60f,
                0.014f,
                cyan
            );

            std::vector<std::string> menuItems;

            if (hasActiveGame)
            {
                menuItems =
                {
                    "CONTINUE",
                    "NEW GAME",
                    "GAME GUIDE",
                    "LEADERBOARD",
                    "QUIT"
                };
            }
            else
            {
                menuItems =
                {
                    "START GAME",
                    "GAME GUIDE",
                    "LEADERBOARD",
                    "QUIT"
                };
            }

            for (int i = 0;
                i < static_cast<int>(menuItems.size());
                i++)
            {
                float topY =
                    0.30f - i * 0.20f;

                glm::vec3 buttonColor =
                    menuSelection == i
                    ? selectedColor
                    : normalColor;

                addRectangle(
                    hudVertices,
                    -0.46f,
                    topY,
                    0.92f,
                    0.14f,
                    buttonColor
                );

                addCenteredText(
                    hudVertices,
                    menuItems[i],
                    topY - 0.025f,
                    0.009f,
                    menuSelection == i
                    ? yellow
                    : white
                );
            }

            addCenteredText(
                hudVertices,
                "UP DOWN SELECT",
                -0.70f,
                0.007f,
                white
            );

            addCenteredText(
                hudVertices,
                "ENTER CHOOSE",
                -0.78f,
                0.007f,
                white
            );

            addCenteredText(
                hudVertices,
                soundEnabled ? "SOUND ON M TOGGLE" : "SOUND OFF M TOGGLE",
                -0.87f,
                0.006f,
                soundEnabled ? cyan : yellow
            );
        }

        // ====================================================
        // 43-29. HUD 렌더링
        // ====================================================

        renderHUD(
            shaderProgram,
            hudVAO,
            hudVBO,
            modelLoc,
            viewLoc,
            projectionLoc,
            hudVertices
        );

        // 한국어 가이드 화면
        if (gameState == GameState::GUIDE)
        {
            renderGuideTexture(
                guideProgram,
                guideVAO,
                guideTexture
            );
        }

        glfwSwapBuffers(window);
    }

    // ========================================================
    // 44. OpenGL 자원 정리
    // ========================================================

    glDeleteVertexArrays(
        1, &spaceshipVAO
    );

    glDeleteBuffers(
        1, &spaceshipVBO
    );

    glDeleteVertexArrays(
        1, &starVAO
    );

    glDeleteBuffers(
        1, &starVBO
    );

    glDeleteVertexArrays(
        1, &planetVAO
    );

    glDeleteBuffers(
        1, &planetVBO
    );

    glDeleteVertexArrays(
        1, &satelliteVAO
    );

    glDeleteBuffers(
        1, &satelliteVBO
    );

    glDeleteVertexArrays(
        1, &asteroidVAO
    );

    glDeleteBuffers(
        1, &asteroidVBO
    );

    glDeleteVertexArrays(
        1, &energyCoreVAO
    );

    glDeleteBuffers(
        1, &energyCoreVBO
    );

    glDeleteVertexArrays(
        1, &hudVAO
    );

    glDeleteBuffers(
        1, &hudVBO
    );

    glDeleteVertexArrays(
        1, &guideVAO
    );

    glDeleteBuffers(
        1, &guideVBO
    );

    if (guideTexture)
        glDeleteTextures(1, &guideTexture);

    if (guideProgram)
        glDeleteProgram(guideProgram);

    glDeleteProgram(shaderProgram);

    stopAudio();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}