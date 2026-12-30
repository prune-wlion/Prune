#pragma once

#include <vector>

namespace prune {

// Monitor work areas and pointer coordinates are in physical desktop pixels.
// right and bottom are exclusive, velocities are pixels/second, +Y points down.
struct Monitor { int left, top, right, bottom, dpi; };

class Placement {
public:
    void screens(const std::vector<Monitor>& monitors); // primary first
    void restore(int x, int y, int dip, bool saved);
    void resize(int dip);
    void center();
    void grab(int x, int y);
    void drag(int x, int y, float dt);
    void release(float quiet);
    void tick(float dt);
    void gravity(bool enabled);
    bool grounded() const;
    // A controller can claim the physical centre for a non-flat surface.
    // The desktop motor remains the fallback for taskbar play and throwing.
    void project(double x,double y,double vx,double vy,int h,bool attached,
                 bool travelling,bool rolling,float impact,double acceleration);
    void unbind();
    bool projected() const {return external_;}
    int heightAt(double x,double y)const {return pixels(screens_[nearest(x,y)]);}
    void allowScreenGrip(bool allow){screenGrip_=allow;}
    bool screenGrip() const {return screenGrip_;}
    void crawler(bool enabled);
    bool thrown() const { return thrown_; } // includes a rebound or a catch after a fling
    int clingSide() const { return wall_.side; } // -1 left, +1 right, 0 detached
    bool climb(int side,float heights);
    void walkTo(int targetX, float speed); // speed in resting heights per second
    void yieldToBed(int side,int boundary){
        if(!crawler_||held_||external_||!grounded())return;
        const int limit=side>0?std::min(boundary,maxX()):std::max(boundary,minX());
        if(walking()&&side*(walkGoal_-limit)>=0)return;
        if(side*(x_-limit)<0||(walking()&&side*(walkGoal_-limit)<0))
            walkTo(limit, 1.7f);
    }
    void stopWalk() { walkSpeed_ = 0; }
    bool walking() const { return walkSpeed_ > 0; }
    void rollTo(int targetX);
    void rollTo(int targetX,float tempo);
    bool rolling() const { return external_?externalRoll_:roll_.elapsed<roll_.duration; }
    void bounce(float direction);
    void hop(float direction);
    // The caller sets the exact landing point for coordinated moves.
    void leapTo(int targetX, float riseHeights);
    int minX() const;
    int maxX() const;
    int minY() const;
    int floorY() const;
    bool sameScreen(const Placement& other) const;
    float fallAcceleration() const; // physical pixels per second squared
    float timeToLand() const;
    float impact() const { return impact_; } // peak landing speed in heights/s on last tick
    void freeze();

    int x() const;
    int y() const;
    int height() const;
    float vx() const { return float(vx_); }
    float vy() const { return float(vy_); }
    bool moving() const {
        if(external_)return travelling_;
        return roll_.duration>0 || walking() || thrown_ || wall_.side || vx_ != 0 || vy_ != 0 || settling_ > 0 || resumePark_
            || (gravity_ && !held_ && !grounded());
    }
    bool dragging() const { return held_; }

private:
    std::vector<Monitor> screens_{{0, 0, 1920, 1080, 96}};
    int active_ = 0, dip_ = 80, height_ = 80;
    double x_ = 960, y_ = 540, vx_ = 0, vy_ = 0;

    bool external_=false,attached_=false,travelling_=false,externalRoll_=false,screenGrip_=true;
    float acceleration_=0;
    bool held_ = false;
    int pointerX_ = 0, pointerY_ = 0, grabHeight_ = 80;
    double offsetX_ = 0, offsetY_ = 0;

    // On release across a seam, ease the visible body onto the target screen
    // while the inertial particle already obeys that screen's bounds.
    double settling_ = 0, dx_ = 0, dy_ = 0, dh_ = 0;
    bool gravity_ = false, resumePark_ = false;
    double flightScale_ = 1;
    struct Roll {
        double from=0, to=0, ramp=0, duration=0, elapsed=0;
    } roll_;
    void advanceRoll(double dt);
    bool crawler_ = false;
    bool thrown_ = false, rebounded_ = false;
    struct Wall {
        int side = 0;
        double top = 0, time = 0, ascent = 0, hold = 0, descent = 0;
    } wall_;
    void detach() { wall_={}; thrown_=rebounded_=false; }
    void attach(int side,double top,bool climbing);
    void slide(double dt);
    double walkSpeed_ = 0, walkGoal_ = 0;
    void crawl(double dt);
    float impact_ = 0;
    double leapDuration_ = 0, elapsed_ = 0, from_ = 0, target_ = 0;
    void guide(double dt);
    void settle();
    double correction() const;
    int pixels(const Monitor& m) const;
    int nearest(double x, double y) const;
    void park();
    void follow();
};

} // namespace prune
