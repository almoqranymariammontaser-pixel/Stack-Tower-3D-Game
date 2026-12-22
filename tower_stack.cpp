#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/freeglut.h>
#include <GL/glu.h>
#include <vector>
#include <string>
#include <sstream>
#include <fstream>
#include <cmath>
#include <cstdlib>
#include <ctime>

// STACK TOWER 3D - Win32, OpenGL and GLU.
// Space: drop | P: pause | R: restart. Layers alternate between X and Z movement.

enum BlockType { NORMAL, FRAGILE, BONUS, HEAVY };

struct Block {
    float x,y,z,w,h,d,mass,r,g,b,moveVelocity;
    float angle,omega,alpha,pivotX,pivotY,pivotZ,offsetX,offsetY,offsetZ;
    int rotationAxis;
    BlockType type;
    bool falling;
};



struct Fragment { 
    float x,y,z,
    w,h,d,
    r,g,b,
    vx,vy,vz, 
    angle,
    spin;
int axis; 
};

struct Placement { float offset,w,d; int axis; };


const float BLOCK_H=1.0f, BASE_SIZE=3.0f, MOVE_LIMIT=7.0f;
bool glutWindowReady=false;

int sw=980, sh=740, score=0, bestScore=0 ,bestHeight=1, combo=0;

float cameraY=2.2f,cameraDistance=10.5f,windClock=0, collapseTime=0, glowTime=0,frameDt=1.0f/60.0f;
bool paused=false,gameOver=false,collapsing=false,hasMoving=false;

Block moving;
std::vector<Block> tower;
std::vector<Fragment> fragments;
std::vector<Placement> runPath,bestPath;
int previousTick=0;


void updateTitle(){
    std::ostringstream s;
s<<"Stack Tower 3D | Level "
<<tower.size()
<<" | Score "<<score
<<" | Best "<<bestScore;
if(glutWindowReady)
glutSetWindowTitle(s.str().c_str());
}

void loadBest(){
    std::ifstream f("tower_best.txt");
    if(!(f>>bestHeight>>bestScore))
    {
        bestHeight=1;
        bestScore=0;
        return;
    }

    bestScore=bestHeight>0?bestHeight-1:0;
    int n=0;
    if(f>>n&&n>=0&&n<10000)
        for(int i=0;i<n;i++){
            Placement p;
            if(f>>p.offset>>p.w>>p.d>>p.axis)
                bestPath.push_back(p);
        }
}

void saveBest(){
    std::ofstream f("tower_best.txt");
    f<<bestHeight<<" "<<bestScore<<"\n"<<bestPath.size()<<"\n";
    for(size_t i=0;i<bestPath.size();i++)
        f<<bestPath[i].offset<<" "<<bestPath[i].w<<" "<<bestPath[i].d<<" "<<bestPath[i].axis<<"\n";}


void hsv(float hue,float &r,float &g,float &b){
    float h=fmodf(hue,360.0f)/60.0f,c=.82f,x=c*(1-fabsf(fmodf(h,2)-1)),m=.1f;
    if(h<1){r=c;g=x;b=0;}
    else if(h<2){r=x;g=c;b=0;}
    else if(h<3){r=0;g=c;b=x;}
    else if(h<4){r=0;g=x;b=c;}
    else if(h<5){r=x;g=0;b=c;}
    else{r=c;g=0;b=x;}r+=m;g+=m;b+=m;}


void layerColor(Block &b,int level){
    hsv(210.0f+115.0f*(1.0f-expf(-level/24.0f))
        ,b.r,b.g,b.b);}


void drawCube(float x,float y,float z,float w,float h,float d,float r,float g,float b,float angle=0,int axis=2){
    glPushMatrix();
    glTranslatef(x,y,z);
    if(angle!=0){
        if(axis==0)
            glRotatef(angle,0,0,1);
        else if(axis==1)
            glRotatef(angle,1,0,0);}

    glScalef(w,h,d);
    glColor3f(r,g,b);
    glutSolidCube(1.0);
    glPopMatrix();
}


void drawBlock(const Block &b){
    drawCube(b.x,b.y,b.z,b.w,b.h,b.d,b.r,b.g,b.b,b.angle,b.rotationAxis);}


void drawGhostCube(float x,float y,float z,float w,float h,float d){
    float X=w/2,Y=h/2,Z=d/2;
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1,.88f,.35f,.72f);
    glLineWidth(2);
    glBegin(GL_LINES);
    glVertex3f(x-X,y-Y,z-Z);
    glVertex3f(x+X,y-Y,z-Z);
    glVertex3f(x+X,y-Y,z-Z);
    glVertex3f(x+X,y+Y,z-Z);
    glVertex3f(x+X,y+Y,z-Z);
    glVertex3f(x-X,y+Y,z-Z);
    glVertex3f(x-X,y+Y,z-Z);
    glVertex3f(x-X,y-Y,z-Z);
    glVertex3f(x-X,y-Y,z+Z);
    glVertex3f(x+X,y-Y,z+Z);
    glVertex3f(x+X,y-Y,z+Z);
    glVertex3f(x+X,y+Y,z+Z);
    glVertex3f(x+X,y+Y,z+Z);
    glVertex3f(x-X,y+Y,z+Z);
    glVertex3f(x-X,y+Y,z+Z);
    glVertex3f(x-X,y-Y,z+Z);
    glVertex3f(x-X,y-Y,z-Z);
    glVertex3f(x-X,y-Y,z+Z);
    glVertex3f(x+X,y-Y,z-Z);
    glVertex3f(x+X,y-Y,z+Z);
    glVertex3f(x+X,y+Y,z-Z);
    glVertex3f(x+X,y+Y,z+Z);
    glVertex3f(x-X,y+Y,z-Z);
    glVertex3f(x-X,y+Y,z+Z);
    glEnd();
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}



void text(float x,float y,const std::string &s){
    if(s.empty())return;
    glPushAttrib(GL_CURRENT_BIT|GL_ENABLE_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glColor3f(.96f,.95f,1);
    glRasterPos2f(x,y);
    for(size_t i=0;i<s.size();i++)
        glutBitmapCharacter(GLUT_BITMAP_9_BY_15,(unsigned char)s[i]);glPopAttrib();}



float blockSpeed(){return 2.15f+7.0f*(1.0f-expf(-score/18.0f))+score*.012f;}
float perfectTolerance(float size){
    return fmaxf(.035f,size*.095f*expf(-score*.027f));
}

BlockType nextType(){
    int n=rand()%100;
if(n<17)
    return FRAGILE;
if(n<31)
    return BONUS;
if(n<44)
    return HEAVY;
return NORMAL;}


void spawnBlock(){
    const Block &top=tower.back();
    moving={};
    moving.h=BLOCK_H;
    moving.type=nextType();
    moving.mass=moving.type==HEAVY?3.2f:1.0f;
    moving.rotationAxis=2;
    moving.w=top.w;
    moving.d=top.d;
    moving.y=top.y+top.h;
    layerColor(moving,(int)tower.size());
    moving.r=.98f;
    moving.g=.79f;
    moving.b=.24f;
    int axis=((int)tower.size()-1)%2; // level 2 moves on X, level 3 on Z, then alternates.
    moving.rotationAxis=axis;
    float speed=blockSpeed();
    moving.moveVelocity=speed;
    if(axis==0){
        moving.z=top.z;
        moving.x=-MOVE_LIMIT;
    }
    else{
        moving.x=top.x;
        moving.z=-MOVE_LIMIT;
    }
    hasMoving=true;
}



void resetGame(){
    tower.clear();
    fragments.clear();
    runPath.clear();
    score=0;combo=0;
    paused=false;
    gameOver=false;
    collapsing=false;
    collapseTime=0;
    cameraY=2.2f;
    cameraDistance=10.5f;
    Block base={};
    base.x=0;
    base.y=.5f;
    base.z=0;
    base.w=BASE_SIZE;
    base.h=BLOCK_H;
    base.d=BASE_SIZE;
    base.mass=1;
    base.type=NORMAL;
    layerColor(base,0);
    tower.push_back(base);
    spawnBlock();
    updateTitle();
}



void addFragment(float x,float y,float z,float w,float d,const Block &source,float side,int axis){
    Fragment f={};
    f.x=x;
    f.y=y;f.z=z;
    f.w=w;
    f.h=BLOCK_H;
    f.d=d;
    f.r=source.r;
    f.g=source.g;
    f.b=source.b;
    f.vy=1.2f;
    f.axis=axis;
    f.spin=side*2.3f;
    if(axis==0)f.vx=side*.7f;
    else f.vz=side*.7f;
    fragments.push_back(f);
}


bool checkStability(){
    for(size_t i=0;i+1<tower.size();i++){
        float mass=0,cx=0,cz=0;
        for(size_t j=i+1;j<tower.size();j++){
            float m=tower[j].mass;
            mass+=m;
            cx+=tower[j].x*m;cz+=tower[j].z*m;
        }
        if(mass<=0)
             continue;
             cx/=mass;
             cz/=mass;
        const Block &support=tower[i];
        bool outX=cx<support.x-support.w/2||cx>support.x+support.w/2;
        bool outZ=cz<support.z-support.d/2||cz>support.z+support.d/2;
        if(outX||outZ){
            int axis=outX?0:1;
            float direction=outX?(cx<support.x?-1.0f:1.0f):(cz<support.z?-1.0f:1.0f);
            float px=axis==0?(direction>0?support.x+support.w/2:support.x-support.w/2):support.x;
            float pz=axis==1?(direction>0?support.z+support.d/2:support.z-support.d/2):support.z;
            float py=support.y+support.h/2;

            for(size_t j=i+1;j<tower.size();j++){
                Block &b=tower[j];b.falling=true;
                b.rotationAxis=axis;
                b.pivotX=px;
                b.pivotY=py;
                b.pivotZ=pz;
                b.offsetX=b.x-px;
                b.offsetY=b.y-py;
                b.offsetZ=b.z-pz;
                b.omega=0;
                b.alpha=axis==0?-direction*2.8f:direction*2.8f;}
            collapsing=true;
            collapseTime=0;
            return false;
        }
    }
    return true;
}


void finishGame(){
    gameOver=true;
    hasMoving=false;
    updateTitle();
}

void placeBlock(){
    if(paused||gameOver||!hasMoving)
        return;
    const Block &top=tower.back();
    int axis=((int)tower.size()-1)%2;
    float minX=moving.x-moving.w/2,maxX=moving.x+moving.w/2;
    float minZ=moving.z-moving.d/2,maxZ=moving.z+moving.d/2;
    float leftX=fmaxf(top.x-top.w/2,minX),rightX=fminf(top.x+top.w/2,maxX),overlapX=rightX-leftX;
    float leftZ=fmaxf(top.z-top.d/2,minZ),rightZ=fminf(top.z+top.d/2,maxZ),overlapZ=rightZ-leftZ;
    float activeSize=axis==0?moving.w:moving.d,activeOverlap=axis==0?overlapX:overlapZ;
    float otherOverlap=axis==0?overlapZ:overlapX;
    float minOverlap=moving.type==HEAVY?activeSize*.28f:(moving.type==BONUS?activeSize*.5f:.08f);

    if(activeOverlap<minOverlap||otherOverlap<.08f){
        addFragment(moving.x,moving.y,moving.z,moving.w,moving.d,moving,1,axis);
        finishGame();
        return;
    
    }
    float tolerance=perfectTolerance(fminf(top.w,top.d));
    bool perfect=fabsf(moving.x-top.x)<=tolerance&&fabsf(moving.z-top.z)<=tolerance;
    bool fragileBreak=moving.type==FRAGILE&&!perfect;
    if(!perfect){
        if(minX<leftX)addFragment((minX+leftX)/2,moving.y,moving.z,leftX-minX,moving.d,moving,-1,0);
        if(rightX<maxX)addFragment((rightX+maxX)/2,moving.y,moving.z,maxX-rightX,moving.d,moving,1,0);
        if(minZ<leftZ)addFragment(moving.x,moving.y,(minZ+leftZ)/2,moving.w,leftZ-minZ,moving,-1,1);
        if(rightZ<maxZ)addFragment(moving.x,moving.y,(rightZ+maxZ)/2,moving.w,maxZ-rightZ,moving,1,1);
    }
    Block placed=moving;
    placed.y=top.y+BLOCK_H;
    placed.angle=0;
    placed.falling=false;
    placed.omega=0;placed.alpha=0;
    placed.x=perfect?top.x:(leftX+rightX)/2;
    placed.z=perfect?top.z:(leftZ+rightZ)/2;
    placed.w=perfect?top.w:overlapX;
    placed.d=perfect?top.d:overlapZ;

    if(fragileBreak){
        addFragment(placed.x,placed.y,placed.z,placed.w,placed.d,placed,1,axis);
        finishGame();
        return;
    }
    if(perfect)
        combo++;
    else combo=0;

    if(perfect&&combo>=4){
        if(axis==0){
            placed.w=fminf(top.w+.12f,BASE_SIZE);
            placed.x=top.x;
        }
        else{
            placed.d=fminf(top.d+.12f,BASE_SIZE);
            placed.z=top.z;
        }
        combo=0;
        glowTime=1.0f;
    }
    score++;
    layerColor(placed,(int)tower.size());
    tower.push_back(placed);
    runPath.push_back({axis==0?placed.x-top.x:placed.z-top.z,placed.w,placed.d,axis});
    bool changed=false;
    if(score>bestScore){
        bestScore=score;
        changed=true;
    }
    if((int)tower.size()>bestHeight){
        bestHeight=(int)tower.size();
        bestPath=runPath;
        changed=true;
    }
    if(changed)saveBest();
    updateTitle();
    hasMoving=false;
    if(!checkStability())
        return;
    spawnBlock();
}


void drawGlowCube(const Block &b){
    float X=b.w/2+.045f,Y=b.h/2+.045f,Z=b.d/2+.045f,a=.35f+.65f*glowTime;
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1,.86f,.22f,a);
    glLineWidth(2.0f+2.0f*glowTime);
    glBegin(GL_LINES);
    glVertex3f(b.x-X,b.y-Y,b.z-Z);
    glVertex3f(b.x+X,b.y-Y,b.z-Z);
    glVertex3f(b.x+X,b.y-Y,b.z-Z);
    glVertex3f(b.x+X,b.y+Y,b.z-Z);
    glVertex3f(b.x+X,b.y+Y,b.z-Z);
    glVertex3f(b.x-X,b.y+Y,b.z-Z);
    glVertex3f(b.x-X,b.y+Y,b.z-Z);
    glVertex3f(b.x-X,b.y-Y,b.z-Z);
    glVertex3f(b.x-X,b.y-Y,b.z+Z);
    glVertex3f(b.x+X,b.y-Y,b.z+Z);
    glVertex3f(b.x+X,b.y-Y,b.z+Z);
    glVertex3f(b.x+X,b.y+Y,b.z+Z);
    glVertex3f(b.x+X,b.y+Y,b.z+Z);
    glVertex3f(b.x-X,b.y+Y,b.z+Z);
    glVertex3f(b.x-X,b.y+Y,b.z+Z);
    glVertex3f(b.x-X,b.y-Y,b.z+Z);
    glVertex3f(b.x-X,b.y-Y,b.z-Z);
    glVertex3f(b.x-X,b.y-Y,b.z+Z);
    glVertex3f(b.x+X,b.y-Y,b.z-Z);
    glVertex3f(b.x+X,b.y-Y,b.z+Z);
    glVertex3f(b.x+X,b.y+Y,b.z-Z);
    glVertex3f(b.x+X,b.y+Y,b.z+Z);
    glVertex3f(b.x-X,b.y+Y,b.z-Z);
    glVertex3f(b.x-X,b.y+Y,b.z+Z);
    glEnd();
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}
void drawWindZone(int axis){
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(.28f,.8f,1,.19f);
    glBegin(GL_QUADS);
    if(axis==0){
        glVertex3f(1.2f,.015f,-5);
        glVertex3f(2.3f,.015f,-5);
        glVertex3f(2.3f,.015f,5);
        glVertex3f(1.2f,.015f,5);
    }
    else{
        glVertex3f(-5,.015f,1.2f);
        glVertex3f(5,.015f,1.2f);
        glVertex3f(5,.015f,2.3f);
        glVertex3f(-5,.015f,2.3f);
    }
    glEnd();

    glColor4f(.65f,.9f,1,.8f);
    glBegin(GL_LINES);
    for(int i=0;i<4;i++){
        float t=-3.5f+i*2.3f+fmodf(windClock,1.0f);
        if(axis==0){
            glVertex3f(1.35f,.025f,t);
            glVertex3f(2.15f,.025f,t);
        }
        else{
            glVertex3f(t,.025f,1.35f);
            glVertex3f(t,.025f,2.15f);
        }
    }
    glEnd();
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawGuide(const Block &b,int axis){
    glDisable(GL_LIGHTING);
    glColor3f(1,.83f,.32f);
    glLineWidth(2);
    glBegin(GL_LINES);
    if(axis==0){
        glVertex3f(b.x-b.w/2,b.y+b.h/2,b.z);
        glVertex3f(b.x-b.w/2,b.y+b.h/2+1.1f,b.z);
        glVertex3f(b.x+b.w/2,b.y+b.h/2,b.z);
        glVertex3f(b.x+b.w/2,b.y+b.h/2+1.1f,b.z);}
    else{
        glVertex3f(b.x,b.y+b.h/2,b.z-b.d/2);
        glVertex3f(b.x,b.y+b.h/2+1.1f,b.z-b.d/2);
        glVertex3f(b.x,b.y+b.h/2,b.z+b.d/2);
        glVertex3f(b.x,b.y+b.h/2+1.1f,b.z+b.d/2);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void drawDirectionArrow(float x,float y,float z,int axis,int direction,bool active){
    glDisable(GL_LIGHTING);
    if(active)
        glColor3f(1,.88f,.28f);
    else 
        glColor3f(.38f,.40f,.52f);
        glLineWidth(active?3.5f:1.5f);
        glBegin(GL_LINES);
    if(axis==0){
        float tip=x+direction*.48f;
        glVertex3f(x,y,z);
        glVertex3f(tip,y,z);
        glVertex3f(tip,y,z);
        glVertex3f(tip-direction*.18f,y+.13f,z);
        glVertex3f(tip,y,z);
        glVertex3f(tip-direction*.18f,y-.13f,z);
    }
    else{
        float tip=z+direction*.48f;
        glVertex3f(x,y,z);
        glVertex3f(x,y,tip);
        glVertex3f(x,y,tip);
        glVertex3f(x+.13f,y,tip-direction*.18f);
        glVertex3f(x,y,tip);
        glVertex3f(x-.13f,y,tip-direction*.18f);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void setupCamera(){
    float highest=tower.empty()?1:tower.back().y+tower.back().h/2;
    float target=2.0f+fmaxf(0,highest-2.0f)*.78f;
    float a=1-expf(-4.5f*frameDt);
    cameraY+=(target-cameraY)*a;
    float wanted=10.5f+fmaxf(0,highest-5)*.22f;
    cameraDistance+=(wanted-cameraDistance)*a;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0,(double)sw/(double)sh,.1,300.0);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    float off=cameraDistance*.70710678f;
    gluLookAt(off,cameraY+cameraDistance,off,0,cameraY,0,0,1,0);
    GLfloat light[]={-4,12,7,1};
    glLightfv(GL_LIGHT0,GL_POSITION,light);
}

void drawHud(){
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();glLoadIdentity();
    glOrtho(0,sw,0,sh,-1,1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    text(18,sh-29,"STACK TOWER 3D   |   SPACE DROP   P PAUSE   R RESTART");
    std::ostringstream a;
    a<<"LEVEL "<<tower.size()<<"   BEST LEVEL "<<bestHeight;
    text(18,sh-53,a.str());std::ostringstream b;
    b<<"SCORE "<<score<<"   BEST SCORE "<<bestScore;
    text(18,sh-77,b.str());std::ostringstream c;
    c<<"WINDOW "<<sw<<"x"<<sh;text(18,sh-101,c.str());
    if(paused||gameOver){
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(.015f,.02f,.08f,.82f);
        glBegin(GL_QUADS);
        glVertex2f(0,0);
        glVertex2f(sw,0);
        glVertex2f(sw,sh);
        glVertex2f(0,sh);
        glEnd();
        glDisable(GL_BLEND);
        if(paused){
            text(sw/2-60,sh/2+18,"PAUSED");
            text(sw/2-175,sh/2-12,"P CONTINUE   |   R RESTART");
        }
        else{
            text(sw/2-80,sh/2+35,"TOWER FELL");
            std::ostringstream r;
            r<<"LEVEL "<<tower.size()<<"   SCORE "<<score;
            text(sw/2-105,sh/2+6,r.str());
            std::ostringstream q;
            q<<"BEST SCORE "<<bestScore;
            text(sw/2-85,sh/2-20,q.str());
            text(sw/2-95,sh/2-52,"PRESS R TO RESTART");
        }
    }
    glEnable(GL_LIGHTING);
    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void drawScene(){
    glViewport(0,0,sw,sh);
    glClearColor(.025f,.035f,.11f,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    setupCamera();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_NORMALIZE);
    drawWindZone(((int)tower.size()-1)%2);
    for(size_t i=0;i<tower.size();i++)
        drawBlock(tower[i]);
    if(glowTime>0&&!tower.empty())
        drawGlowCube(tower.back());
    int ghostIndex=(int)tower.size()-1;
    if(!gameOver&&ghostIndex>=0&&ghostIndex<(int)bestPath.size()){
        Placement p=bestPath[ghostIndex];
        const Block &t=tower.back();
        float x=t.x,z=t.z,w=p.w,d=p.d;
        if(p.axis==0)x+=p.offset;
        else z+=p.offset;
        drawGhostCube(x,t.y+BLOCK_H,z,w,BLOCK_H,d);
    }
    if(hasMoving){
        int axis=((int)tower.size()-1)%2;
        int direction=moving.moveVelocity>=0?1:-1;
        drawBlock(moving);
        drawGuide(tower.back(),axis);
        if(axis==0){
            drawDirectionArrow(moving.x-moving.w/2-.35f,moving.y+.75f,moving.z,axis,-1,direction==-1);
            drawDirectionArrow(moving.x+moving.w/2+.35f,moving.y+.75f,moving.z,axis,1,direction==1);
        }
        else{
            drawDirectionArrow(moving.x,moving.y+.75f,moving.z-moving.d/2-.35f,axis,-1,direction==-1);
            drawDirectionArrow(moving.x,moving.y+.75f,moving.z+moving.d/2+.35f,axis,1,direction==1);
        }}
    for(size_t i=0;i<fragments.size();i++){
        Fragment &f=fragments[i];
        drawCube(f.x,f.y,f.z,f.w,f.h,f.d,f.r,f.g,f.b,f.angle,f.axis);
    }
    drawHud();
    glutSwapBuffers();
}


void keyboard(unsigned char key,int,int){
    if((key=='p'||key=='P')&&!gameOver)paused=!paused;
    else if(key=='r'||key=='R')resetGame();
    else if(key==' ')placeBlock();
    else if(key==27)glutLeaveMainLoop();
}



void reshape(int w,int h){
    sw=w;
    sh=h>0?h:1;
    glViewport(0,0,sw,sh);
}
void update(int){
    int now=glutGet(GLUT_ELAPSED_TIME);
    float dt=(now-previousTick)/1000.0f;
    previousTick=now;
    if(dt>.05f)dt=.05f;
    frameDt=dt;windClock+=dt;
    if(glowTime>0)glowTime-=dt;
    if(!paused&&!gameOver){
        if(hasMoving){
            int axis=((int)tower.size()-1)%2;
            float force=0;
            float pos=axis==0?moving.x:moving.z;
            if(pos>1.2f&&pos<2.3f)
                force=sinf(windClock*2.4f)*1.2f;
            moving.moveVelocity+=force*dt;
            float *p=axis==0?&moving.x:&moving.z;
            *p+=moving.moveVelocity*dt;
            float half=axis==0?moving.w/2:moving.d/2;
            float min=-MOVE_LIMIT+half,max=MOVE_LIMIT-half;
            if(*p>=max){*p=max;moving.moveVelocity=-fabsf(moving.moveVelocity);
            }
            if(*p<=min){
                *p=min;
                moving.moveVelocity=fabsf(moving.moveVelocity);
            }
        }
        for(size_t i=0;i<fragments.size();i++){
            Fragment &f=fragments[i];
            f.x+=f.vx*dt;
            f.y+=f.vy*dt;
            f.z+=f.vz*dt;

            f.vy-=5.5f*dt;

            f.angle+=f.spin*dt*25;
        }
        for(size_t i=0;i<tower.size();
            i++)
            if(tower[i].falling){
                Block &b=tower[i];
                b.omega+=b.alpha*dt;
                b.angle+=b.omega*dt*57.29578f;
                float q=b.angle*.0174532925f,c=cosf(q),s=sinf(q);
                b.x=b.pivotX+b.offsetX;
                b.y=b.pivotY+b.offsetY;
                b.z=b.pivotZ+b.offsetZ;
                if(b.rotationAxis==0){
                    b.x=b.pivotX+c*b.offsetX-s*b.offsetY;
                    b.y=b.pivotY+s*b.offsetX+c*b.offsetY;
                }
                else{b.y=b.pivotY+c*b.offsetY-s*b.offsetZ;
                b.z=b.pivotZ+s*b.offsetY+c*b.offsetZ;
                }
            }
        if(collapsing){
            collapseTime+=dt;
            if(collapseTime>1.4f){
                collapsing=false;finishGame();
            }
        }
    }
    glutPostRedisplay();glutTimerFunc(16,update,0);
}
int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR,int){
    int argc=1;char programName[]="StackTower";
    char* argv[]={programName,0};
    glutInit(&argc,argv);
    glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGB|GLUT_DEPTH);
    glutInitWindowSize(sw,sh);
    glutCreateWindow("Stack Tower 3D");
    glutWindowReady=true;
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
    GLfloat ambient[]={.34f,.34f,.42f,1};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT,ambient);
    srand((unsigned)time(0));
    loadBest();
    resetGame();
    glutDisplayFunc(drawScene);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE,GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    previousTick=glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(16,update,0);
    glutMainLoop();
    return 0;
}


