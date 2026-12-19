#pragma once
#include <math.h>
#include <stdint.h>

struct RoadPoint { int x,y; };
constexpr RoadPoint POINTS[]={{25,75},{76,75},{76,25},{155,25},{155,75}};
constexpr char POINT_NAMES[]="KJBDS";
struct Road { int a,b,length; };
constexpr Road ROADS[]={{0,1,51},{1,4,79},{1,2,50},{2,3,79},{3,4,50}};
constexpr int ROAD_COUNT=5, POINT_COUNT=5;

class TimedRoads {
public:
  enum Phase { Idle, Turn, Travel, Back, Wait };
  struct Motion { int forward, turn; };
  TimedRoads(float driveRate,float turnRate,bool allowBack,int stopCm)
      : driveRate(driveRate), reverseRate(driveRate), leftRate(turnRate), rightRate(turnRate),
        allowBack(allowBack), stopCm(stopCm), rearStopCm(stopCm), turnStopCm(12) {}

  int point=-1, heading=0, goal=-1;
  Phase phase=Idle;
  unsigned blocked=0;
  const char* message="Set the actual starting point";

  bool setStart(int p,int h) {
    if (phase!=Idle || p<0 || p>=POINT_COUNT || h<0 || h>3) return false;
    point=p; heading=h; message="Starting position set";
    return true;
  }

  bool go(int destination) {
    if (point<0 || destination<0 || destination>=POINT_COUNT || phase!=Idle) return false;
    goal=destination;
    chooseLane();
    return true;
  }

  void halt(const char* reason) {
    if (phase!=Idle && progress>0) point=-1;
    phase=Idle; progress=0; goal=-1; message=reason;
  }

  void manual() {
    halt("Manual control. Set start before automatic driving");
    point=-1;
  }

  void update(float seconds,int front,int rear,bool freshFront=false) {
    if (phase==Idle) return;
    if (phase==Wait) {
      if (!freshFront) return;
      const bool clear=resumePhase==Travel ? !near(front,stopCm+5)
                                           : !near(front,turnStopCm+5) && !near(rear,turnStopCm+5);
      clearSamples=clear ? clearSamples+1 : 0;
      if (clearSamples>=3) {
        if (resumePhase==Travel) blocked&=~(1U<<lane);
        phase=resumePhase;
        message="Road clear. Resuming route";
      }
      return;
    }
    if (phase==Turn) {
      progress+=seconds*(turnDirection<0?leftRate:rightRate);
      if (near(front,turnStopCm)||near(rear,turnStopCm)) { waitForClearance(Turn); return; }
      if (progress>=turnDegrees) {
        heading=laneHeading; progress=0; phase=Travel;
      }
      return;
    }
    if (phase==Back) {
      if (rear<=rearStopCm) { halt("Rear clearance lost. Set start after recovery"); return; }
      progress-=seconds*reverseRate;
      if (progress<=0) { progress=0; chooseLane(); }
      return;
    }
    progress+=seconds*driveRate;
    if (near(front,stopCm)) {
      blocked|=1U<<lane;
      if (progress<=3 && shortestFirst()>=0) { progress=0; chooseLane(); }
      else if (progress>3 && allowBack && reverseRate>0 && rear>rearStopCm) {
        phase=Back; message="Lane blocked. Reversing to junction";
      } else waitForClearance(Travel);
      return;
    }
    if (progress>=ROADS[lane].length) {
      point=next; progress=0; chooseLane();
    }
  }

  Motion motion() const {
    if (phase==Travel) return {1,0};
    if (phase==Back) return {-1,0};
    if (phase==Turn) return {0,turnDirection};
    return {0,0};
  }

  int nextRoad() const { return phase==Idle ? -1 : lane; }
  void calibrate(float forward,float reverse,float left,float right,int front,int rear,int pivot) {
    driveRate=forward; reverseRate=reverse; leftRate=left; rightRate=right;
    stopCm=front; rearStopCm=rear; turnStopCm=pivot;
  }
  static bool near(int cm,int limit) { return limit>0 && cm>=0 && cm<=limit; }

private:
  float driveRate,reverseRate,leftRate,rightRate;
  const bool allowBack;
  int stopCm,rearStopCm,turnStopCm;
  int lane=-1,next=-1,laneHeading=0,turnDirection=0,turnDegrees=0;
  float progress=0;
  Phase resumePhase=Idle;
  int clearSamples=0;

  void waitForClearance(Phase movement) {
    phase=Wait;
    resumePhase=movement;
    clearSamples=0;
    message=movement==Travel ? "Road blocked. Waiting for it to clear" : "Obstacle close. Waiting to finish the turn";
  }

  int shortestFirst() const {
    int cost[POINT_COUNT], first[POINT_COUNT];
    bool visited[POINT_COUNT]={};
    for (int i=0;i<POINT_COUNT;++i) { cost[i]=32767; first[i]=-1; }
    cost[point]=0;
    for (int step=0;step<POINT_COUNT;++step) {
      int node=-1;
      for (int i=0;i<POINT_COUNT;++i)
        if (!visited[i] && cost[i]<32767 && (node<0 || cost[i]<cost[node])) node=i;
      if (node<0 || node==goal) break;
      visited[node]=true;
      for (int r=0;r<ROAD_COUNT;++r) {
        if (blocked&(1U<<r)) continue;
        const Road road=ROADS[r];
        const int other=road.a==node ? road.b : road.b==node ? road.a : -1;
        if (other>=0 && cost[node]+road.length<cost[other]) {
          cost[other]=cost[node]+road.length;
          first[other]=node==point ? r : first[node];
        }
      }
    }
    return first[goal];
  }

  void chooseLane() {
    if (point==goal) { halt("Estimated arrival"); return; }
    lane=shortestFirst();
    if (lane<0) { halt("No open road to the destination"); return; }
    next=ROADS[lane].a==point ? ROADS[lane].b : ROADS[lane].a;
    const int dx=POINTS[next].x-POINTS[point].x,dy=POINTS[next].y-POINTS[point].y;
    laneHeading=dx>0 ? 0 : dx<0 ? 2 : dy>0 ? 1 : 3;
    const int quarterTurns=(laneHeading-heading+4)%4;
    turnDirection=quarterTurns==3 ? -1 : 1;
    turnDegrees=(quarterTurns==3 ? 1 : quarterTurns)*90;
    if (turnDegrees && (turnDirection<0?leftRate:rightRate)==0) {
      halt("Measure this turn speed before using automatic drive"); return;
    }
    phase=turnDegrees ? Turn : Travel;
    message=blocked ? "Following shortest open road" : "Following built-in road";
  }
};
