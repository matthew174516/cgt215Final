// Breakout.cpp : Breakout (1976)

/*
sound effect credit

// Starting Sound Effect
8-Bit Arcade Video Game Start Sound Effect, Gun Reload and Jump !! by FartBiscuit1700 -- https://freesound.org/s/368691/ -- License: Creative Commons 0

// Brick Destroy Sound Effect
SFX_ext_brick throw_ 242031 Wian Heyns_OWsfx by vreemdemens -- https://freesound.org/s/765772/ -- License: Attribution NonCommercial 4.0

*/


//includes
#include <iostream>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <SFML/Graphics.hpp>
#include <SFPhysics.h>
#include <SFML/Audio.hpp>

using namespace std;
using namespace sf;
using namespace sfp;

//constant floats set settings that can change game difficulty
const float KB_SPEED = 0.5; //pixels/ms speed
const float BALL_SPEED = 0.4;    // ball speed on level 1 pixels/ms
const float PADDLE_WIDTH = 100;
const float PADDLE_HEIGHT = 15;
const float BALL_RADIUS = 8;
const float WALL_THICKNESS = 10;

const float MAX_BOUNCE_ANGLE = 1.05;  // max angle the ball can fly when hit off the paddle in radians, about 60 degrees

const int BRICK_ROWS = 8;
const int BRICK_COLS = 10;
const int NUM_BRICKS = BRICK_ROWS * BRICK_COLS;   // 80 bricks total
const float BRICK_HEIGHT = 20;
const float BRICK_GAP = 4;       // space between bricks
const float BRICK_TOP = 60;      // y of the first row, this leaves room for the words on the top of the screen
const int NUM_LEVELS = 2;

// One value per color group:             red              orange          green              yellow
const Color GROUP_COLORS[4] = { Color(255, 0, 0), Color(255, 165, 0), Color(0, 255, 0), Color(255, 255, 0) };
const int GROUP_POINTS[4] = { 7, 5, 3, 1 };
const int GROUP_HP[4] = { 2, 2, 1, 1 };   // HP of colored bricks, red and orange have 2HP, green and yellow have 1HP

// make level 2 harder
const float LEVEL2_BALL_SPEED = 0.52;   // 30% faster
const float LEVEL2_PADDLE_WIDTH = 70;   // 30% smaller

//power up stuff
const int POWERUP_CHANCE = 20;
const float POWERUP_FALL_SPEED = 0.12;  // pixels/ms fall spd
const float POWERUP_RADIUS = 12;
const int POWERUP_DURATION_MS = 10000;  // wider paddle upgrade and double damage upgrade last 10 seconds
const float WIDE_PADDLE_SCALE = 1.5;    // wide paddle upgrade is 50% wider

const int POWER_WIDE = 0;
const int POWER_LIFE = 1;
const int POWER_DAMAGE = 2;

// Text alignment options for ShowText
const int ALIGN_LEFT = 0;
const int ALIGN_CENTER = 1;
const int ALIGN_RIGHT = 2;

struct Brick {
    PhysicsRectangle box;   // position and size
    int group;              // color group
    int hp;
    bool alive;             // is/isn't destroyed
};

struct PowerUp {
    int type;       // POWER_WIDE, POWER_LIFE or POWER_DAMAGE
    Vector2f pos;   // center of the circle
    bool active;    // false = empty slot
};

// Moves the paddle with the arrow keys
void MovePaddle(PhysicsRectangle& paddle, int elapsedMS) {
    Vector2f newPos(paddle.getCenter());
    if (Keyboard::isKeyPressed(Keyboard::Right)) {
        newPos.x = newPos.x + (KB_SPEED * elapsedMS);
    }
    if (Keyboard::isKeyPressed(Keyboard::Left)) {
        newPos.x = newPos.x - (KB_SPEED * elapsedMS);
    }
    // makes sure it doesnt go off screen
    float halfWidth = paddle.getSize().x / 2;
    float minX = WALL_THICKNESS + halfWidth;
    float maxX = 800 - WALL_THICKNESS - halfWidth;
    if (newPos.x < minX) newPos.x = minX;
    if (newPos.x > maxX) newPos.x = maxX;

    paddle.setCenter(newPos);
}

void SetPaddleWidth(PhysicsRectangle& paddle, float width) {
    paddle.setSize(Vector2f(width, PADDLE_HEIGHT));
}

// Velocity pointing angle in radians. Makes ball bounce at correct angle
Vector2f VelocityAtAngle(float angle, float speed) {
    return Vector2f(sin(angle) * speed, -cos(angle) * speed);
}

// True if the ball or a powerup overlaps a brick or the paddle. Collision detection
bool CircleTouchesBox(Vector2f center, float radius, PhysicsRectangle& box) {
    float distanceX = abs(center.x - box.getCenter().x);
    float distanceY = abs(center.y - box.getCenter().y);
    bool overlapX = distanceX < (box.getSize().x / 2 + radius);
    bool overlapY = distanceY < (box.getSize().y / 2 + radius);
    return overlapX && overlapY;
}

// Bounces the ball off a brick/wall/paddle. The side with the smaller overlap is the
// side the ball came in through, so that direction gets flipped, making it go the direction it should
void BounceOffBox(Vector2f& ballPos, Vector2f& ballVel, PhysicsRectangle& box) {
    Vector2f boxCenter = box.getCenter();
    Vector2f boxSize = box.getSize();

    float overlapX = (boxSize.x / 2 + BALL_RADIUS) - abs(ballPos.x - boxCenter.x);
    float overlapY = (boxSize.y / 2 + BALL_RADIUS) - abs(ballPos.y - boxCenter.y);

    if (overlapX < overlapY) {
        // Hit the left or right side
        if (ballPos.x < boxCenter.x) {
            ballVel.x = -abs(ballVel.x);
            ballPos.x = ballPos.x - overlapX;
        }
        else {
            ballVel.x = abs(ballVel.x);
            ballPos.x = ballPos.x + overlapX;
        }
    }
    else {
        // Hit the top or bottom
        if (ballPos.y < boxCenter.y) {
            ballVel.y = -abs(ballVel.y);
            ballPos.y = ballPos.y - overlapY;
        }
        else {
            ballVel.y = abs(ballVel.y);
            ballPos.y = ballPos.y + overlapY;
        }
    }
}

// draws wall/brick/paddle on its hit box
void DrawBox(RenderWindow& window, PhysicsRectangle& box, Color color) {
    RectangleShape shape(box.getSize());
    shape.setOrigin(box.getSize().x / 2, box.getSize().y / 2);
    shape.setPosition(box.getCenter());
    shape.setFillColor(color);
    window.draw(shape);
}

// Draws text. align says whether x is the left edge, middle, or right edge.
void ShowText(RenderWindow& window, Font& fnt, string message,
    float x, float y, int size, int align) {
    Text text;
    text.setFont(fnt);
    text.setString(message);
    text.setCharacterSize(size);

    float width = text.getGlobalBounds().width;
    if (align == ALIGN_CENTER) x = x - (width / 2);
    if (align == ALIGN_RIGHT) x = x - width;

    text.setPosition(x, y);
    window.draw(text);
}

Color PowerColor(int type) {
    if (type == POWER_WIDE) return Color(0, 150, 255);  // blue
    if (type == POWER_LIFE) return Color(255, 80, 160); // pink
    return Color(170, 0, 255);                          // purple
}

string PowerLabel(int type) {
    if (type == POWER_WIDE) return "W";  //wide upgrade
    if (type == POWER_LIFE) return "+1"; //extra life
    return "2x";                         //double dmg
}

// Draws a power-up as a colored circle with its label in the middle.
void DrawPowerUp(RenderWindow& window, PowerUp& p, Font& fnt) {
    CircleShape circle(POWERUP_RADIUS);
    circle.setOrigin(POWERUP_RADIUS, POWERUP_RADIUS);
    circle.setPosition(p.pos);
    circle.setFillColor(PowerColor(p.type));
    circle.setOutlineColor(Color::White);
    circle.setOutlineThickness(2);
    window.draw(circle);

    Text label;
    label.setFont(fnt);
    label.setString(PowerLabel(p.type));
    label.setCharacterSize(13);
    label.setFillColor(Color::White);
    FloatRect b = label.getLocalBounds();
    label.setOrigin(b.left + b.width / 2, b.top + b.height / 2);
    label.setPosition(p.pos);
    window.draw(label);
}

// creates the grid of bricks
void BuildBricks(Brick bricks[]) {
    float playWidth = 800 - (2 * WALL_THICKNESS);
    float cellWidth = playWidth / BRICK_COLS;

    for (int row = 0; row < BRICK_ROWS; row++) {
        for (int col = 0; col < BRICK_COLS; col++) {
            int i = row * BRICK_COLS + col;
            float x = WALL_THICKNESS + (cellWidth * col) + (cellWidth / 2);
            float y = BRICK_TOP + ((BRICK_HEIGHT + BRICK_GAP) * row) + (BRICK_HEIGHT / 2);

            bricks[i].box.setSize(Vector2f(cellWidth - BRICK_GAP, BRICK_HEIGHT));
            bricks[i].box.setCenter(Vector2f(x, y));
            bricks[i].group = row / 2;   // 2 rows per color group
            bricks[i].hp = GROUP_HP[bricks[i].group];
            bricks[i].alive = true;
        }
    }
}

// when a brick goes from 2hp to 1hp (the red and orange ones), they darken to indicate the hp loss
Color BrickColor(Brick& brick) {
    Color c = GROUP_COLORS[brick.group];
    if (brick.hp < GROUP_HP[brick.group]) {
        c = Color(c.r / 2, c.g / 2, c.b / 2);
    }
    return c;
}

void DrawBricks(RenderWindow& window, Brick bricks[]) {
    for (int i = 0; i < NUM_BRICKS; i++) {
        if (bricks[i].alive) {
            DrawBox(window, bricks[i].box, BrickColor(bricks[i]));
        }
    }
}



// main

int main()
{
    srand(time(0));   // different power-up drops each game

    RenderWindow window(VideoMode(800, 600), "Breakout");
    World world(Vector2f(0, 0));

    int score = 0;
    int lives = 3;
    int level = 1;
    bool gameWon = false;

    float ballSpeed = BALL_SPEED;           // changes on lvl 2
    float basePaddleWidth = PADDLE_WIDTH;   // changes on lvl 2

    SoundBuffer popBuffer;                                    // reminder to find a different sound for these
    if (!popBuffer.loadFromFile("Audio/brickBreak.wav")) {
        cout << "could not load brickBreak.wav" << endl;
        exit(5);
    }
    Sound popSound;
    popSound.setBuffer(popBuffer);

    Music music;
    if (!music.openFromFile("Audio/gameStart.wav")) {
        cout << "Failed to load gameStart.wav ";
        exit(6);
    }
    music.play();

    Font fnt;
    if (!fnt.loadFromFile("fonts/arial.ttf")) {
        cout << "Could not load font." << endl;
        exit(3);
    }

    // Paddle
    PhysicsRectangle paddle;
    paddle.setSize(Vector2f(PADDLE_WIDTH, PADDLE_HEIGHT));
    paddle.setCenter(Vector2f(400, 570));
    paddle.setStatic(true);
    world.AddPhysicsBody(paddle);

    // Walls
    PhysicsRectangle top;
    top.setSize(Vector2f(800, WALL_THICKNESS));
    top.setCenter(Vector2f(400, WALL_THICKNESS / 2));
    top.setStatic(true);
    world.AddPhysicsBody(top);

    PhysicsRectangle left;
    left.setSize(Vector2f(WALL_THICKNESS, 600));
    left.setCenter(Vector2f(WALL_THICKNESS / 2, 300));
    left.setStatic(true);
    world.AddPhysicsBody(left);

    PhysicsRectangle right;
    right.setSize(Vector2f(WALL_THICKNESS, 600));
    right.setCenter(Vector2f(800 - (WALL_THICKNESS / 2), 300));
    right.setStatic(true);
    world.AddPhysicsBody(right);

    Color wallColor(120, 120, 120);   // gray

    // Ball 
    CircleShape ball(BALL_RADIUS);
    ball.setOrigin(BALL_RADIUS, BALL_RADIUS);   // so the position is the center
    Vector2f ballPos;
    Vector2f ballVel;
    bool ballInPlay = false;   // false = waiting on the paddle

    // Bricks
    Brick bricks[NUM_BRICKS];
    BuildBricks(bricks);
    int bricksLeft = NUM_BRICKS;

    // Powerups: one slot per brick, so powerUps[i] is the one dropped by bricks[i]
    PowerUp powerUps[NUM_BRICKS];
    for (int i = 0; i < NUM_BRICKS; i++) {
        powerUps[i].active = false;
    }
    int wideTimeLeft = 0;     // power up timer
    int damageTimeLeft = 0;   // <---

    Clock clock;
    Time lastTime(clock.getElapsedTime());
    Time currentTime(lastTime);

    // game open and work
    while (window.isOpen() && lives > 0 && !gameWon) {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) {
                window.close();
            }
        }

        currentTime = clock.getElapsedTime();
        Time deltaTime = currentTime - lastTime;
        long deltaMS = deltaTime.asMilliseconds();

        if (deltaMS > 9) {
            lastTime = currentTime;
            world.UpdatePhysics(deltaMS);
            MovePaddle(paddle, deltaMS);

            // move the ball 1ms at a time so it cant go through bricks or walls
            for (int ms = 0; ms < deltaMS && ballInPlay && bricksLeft > 0; ms++) {
                ballPos = ballPos + ballVel;

                // Walls
                if (ballPos.x - BALL_RADIUS < WALL_THICKNESS) {
                    ballPos.x = WALL_THICKNESS + BALL_RADIUS;
                    ballVel.x = abs(ballVel.x);
                }
                if (ballPos.x + BALL_RADIUS > 800 - WALL_THICKNESS) {
                    ballPos.x = 800 - WALL_THICKNESS - BALL_RADIUS;
                    ballVel.x = -abs(ballVel.x);
                }
                if (ballPos.y - BALL_RADIUS < WALL_THICKNESS) {
                    ballPos.y = WALL_THICKNESS + BALL_RADIUS;
                    ballVel.y = abs(ballVel.y);
                }

                //  makes the ball change angle based on where it was hit
                if (ballVel.y > 0 && CircleTouchesBox(ballPos, BALL_RADIUS, paddle)) {
                    float halfWidth = paddle.getSize().x / 2;
                    float offset = (ballPos.x - paddle.getCenter().x) / halfWidth;
                    if (offset < -1) offset = -1;
                    if (offset > 1) offset = 1;

                    ballVel = VelocityAtAngle(offset * MAX_BOUNCE_ANGLE, ballSpeed);
                    ballPos.y = paddle.getCenter().y - (PADDLE_HEIGHT / 2) - BALL_RADIUS;
                }

                // brick logic
                for (int i = 0; i < NUM_BRICKS; i++) {
                    if (bricks[i].alive && CircleTouchesBox(ballPos, BALL_RADIUS, bricks[i].box)) {
                        BounceOffBox(ballPos, ballVel, bricks[i].box);
                        popSound.play();

                        if (damageTimeLeft > 0) {        //account for double dmg powerup
                            bricks[i].hp = bricks[i].hp - 2;
                        }
                        else {
                            bricks[i].hp = bricks[i].hp - 1;
                        }

                        if (bricks[i].hp <= 0) {
                            bricks[i].alive = false;
                            bricksLeft--;
                            score = score + GROUP_POINTS[bricks[i].group];

                            // maybe drop a power from this brick
                            if (rand() % 100 < POWERUP_CHANCE) {
                                powerUps[i].active = true;
                                powerUps[i].type = rand() % 3;
                                powerUps[i].pos = bricks[i].box.getCenter();
                            }
                        }
                        break;
                    }
                }

                // Ball fell off, lose a life and any active power ups
                if (ballPos.y - BALL_RADIUS > 600) {
                    ballInPlay = false;
                    lives = lives - 1;
                    wideTimeLeft = 0;
                    damageTimeLeft = 0;
                    SetPaddleWidth(paddle, basePaddleWidth);
                }
            }

            // falling power ups
            for (int p = 0; p < NUM_BRICKS; p++) {
                if (!powerUps[p].active) {
                    continue;
                }

                powerUps[p].pos.y = powerUps[p].pos.y + (POWERUP_FALL_SPEED * deltaMS);

                if (CircleTouchesBox(powerUps[p].pos, POWERUP_RADIUS, paddle)) {    //if player catches powerup
                    if (powerUps[p].type == POWER_WIDE) {
                        wideTimeLeft = POWERUP_DURATION_MS;
                        SetPaddleWidth(paddle, basePaddleWidth * WIDE_PADDLE_SCALE);
                    }
                    else if (powerUps[p].type == POWER_LIFE) {
                        lives++;
                    }
                    else {
                        damageTimeLeft = POWERUP_DURATION_MS;
                    }
                    powerUps[p].active = false;
                }
                else if (powerUps[p].pos.y - POWERUP_RADIUS > 600) {
                    powerUps[p].active = false;   // player missed power up drop
                }
            }

            // power up timers counting down
            if (wideTimeLeft > 0) {
                wideTimeLeft = wideTimeLeft - deltaMS;
                if (wideTimeLeft <= 0) {
                    wideTimeLeft = 0;
                    SetPaddleWidth(paddle, basePaddleWidth);
                }
            }
            if (damageTimeLeft > 0) {
                damageTimeLeft = damageTimeLeft - deltaMS;
                if (damageTimeLeft < 0) {
                    damageTimeLeft = 0;
                }
            }

            // once all bricks are dead, check if player moves on to next level or display win
            if (bricksLeft == 0) {
                if (level < NUM_LEVELS) {
                    level++;
                    BuildBricks(bricks);
                    bricksLeft = NUM_BRICKS;
                    ballInPlay = false;

                    // clear power ups
                    for (int p = 0; p < NUM_BRICKS; p++) {
                        powerUps[p].active = false;
                    }
                    wideTimeLeft = 0;
                    damageTimeLeft = 0;

                    // Level 2: faster ball, smaller paddle
                    ballSpeed = LEVEL2_BALL_SPEED;
                    basePaddleWidth = LEVEL2_PADDLE_WIDTH;
                    SetPaddleWidth(paddle, basePaddleWidth);
                }
                else {
                    gameWon = true;
                }
            }

            // Ball sits on the paddle until player starts game
            if (!ballInPlay) {
                ballPos.x = paddle.getCenter().x;
                ballPos.y = paddle.getCenter().y - (PADDLE_HEIGHT / 2) - BALL_RADIUS - 2;

                if (lives > 0 && Keyboard::isKeyPressed(Keyboard::Space)) {
                    ballInPlay = true;
                    ballVel = Vector2f(0, -ballSpeed);   // straight up
                }
            }

            // drawing walls and bricks
            window.clear();

            DrawBox(window, top, wallColor);
            DrawBox(window, left, wallColor);
            DrawBox(window, right, wallColor);
            DrawBricks(window, bricks);

            for (int p = 0; p < NUM_BRICKS; p++) {
                if (powerUps[p].active) {
                    DrawPowerUp(window, powerUps[p], fnt);
                }
            }

            // make paddle blue while wide power is active to match the power up
            if (wideTimeLeft > 0) {
                DrawBox(window, paddle, PowerColor(POWER_WIDE));
            }
            else {
                DrawBox(window, paddle, Color::White);
            }

            // make ball purple during double damage to indicate effect
            if (lives > 0) {
                ball.setPosition(ballPos);
                if (damageTimeLeft > 0) {
                    ball.setFillColor(PowerColor(POWER_DAMAGE));
                }
                else {
                    ball.setFillColor(Color::White);
                }
                window.draw(ball);
            }

            ShowText(window, fnt, "Score: " + to_string(score), WALL_THICKNESS + 5, WALL_THICKNESS, 30, ALIGN_LEFT);
            ShowText(window, fnt, "Level " + to_string(level), 400, WALL_THICKNESS, 30, ALIGN_CENTER);
            ShowText(window, fnt, "Lives: " + to_string(lives), 785, WALL_THICKNESS, 30, ALIGN_RIGHT);

            // active power ups with seconds left
            string active = "";
            if (wideTimeLeft > 0) {
                active = active + "WIDE PADDLE " + to_string(wideTimeLeft / 1000 + 1) + "s   ";
            }
            if (damageTimeLeft > 0) {
                active = active + "2x DAMAGE " + to_string(damageTimeLeft / 1000 + 1) + "s";
            }
            ShowText(window, fnt, active, WALL_THICKNESS + 5, 530, 18, ALIGN_LEFT);

            if (!ballInPlay && lives > 0) {
                ShowText(window, fnt, "LEVEL " + to_string(level), 400, 340, 40, ALIGN_CENTER);
                ShowText(window, fnt, "Press SPACE to launch", 400, 400, 24, ALIGN_CENTER);
            }

            window.display();
        }
    }

    // end game
    string endMessage = "GAME OVER";
    if (gameWon) {
        endMessage = "YOU WIN!";
    }

    while (window.isOpen()) {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) {
                window.close();
            }
        }

        window.clear();
        DrawBox(window, top, wallColor);
        DrawBox(window, left, wallColor);
        DrawBox(window, right, wallColor);
        DrawBricks(window, bricks);
        DrawBox(window, paddle, Color::White);
        ShowText(window, fnt, endMessage, 400, 255, 48, ALIGN_CENTER);
        ShowText(window, fnt, "Final Score: " + to_string(score), 400, 350, 30, ALIGN_CENTER);
        window.display();
    }
}