#include <stdio.h>
#include <time.h>
//存储游戏区域的数组，（0，0）为左上角，（19，9）为右下角
int playaera[20][10], bufferaera[20][10], scores[5]={0, 100, 300, 500, 800}, score;
int (*play)[10]=playaera, (*buffer)[10]=bufferaera;
//double weight[6]={-4.500158825082766, 3.4181268101392694, -3.2178882868487753, -9.348695305445199, -7.899265427351652, -3.3855972247263626};//原始参数
//double weight[6]={-1.500052941694255, 1.1293756033797231, -1.072627622829251,  -3.116231766848173, -2.633088475783884, -1.1285324082421208};
//double weight[6]={-1.4703503772430877, 1.8222408497112836, -1.2561658906945525, -3.0109099293862176, -2.2398182003530067, -1.1167120807264102};遗传算法迭代40代
//double weight[6]={-1.600106, 0.188183, -0.998474, -3.515813,-2.263374,-1.462610};///cames 迭代100代
//double weight[6] = { -1.90851, 0.2349, -1.869604, -7.47118, -1.670091, -1.147654 };
//double weight[6] = { -1.916171, 0.08339, -1.248728, -6.663971, -1.153079, -1.732872};//474w,稳定性很强
//double weight[6]={-2.3363577,  -0.30475612, -1.10397805, -7.36301555, -1.04106338, -1.57566337};////迭代20代，效果尚可，477w
//double weight[6]={-2.226059, -0.507668, -1.22913, -7.32321, -1.30716, -1.520684};  //479w，稳定性适中
//double weight[6]={-1.987664, 0.144804, -1.866522, -7.489783, -1.286662, -1.278233};   //疑似过拟合不稳定，480w
//double weight[6] = { -1.90851, 0.2349, -1.869604, -7.47118, -1.670091, -1.147654 };  //481w,稳定性比上不足比下有余

//double  weight[6] = { -1.789286, 0.043767, -1.685424, -6.642901, -1.790974, -1.530677 };//477w
double weight[6] = { -1.916171, 0.08339, -1.248728, -6.663971, -1.153079, -1.732872 };//474w

//角度用0, 1, 2, 3表示，coord表示坐标,value表示权值
struct plan{
    int angle, xcoord, ycoord;
    double value;
};
//存储方块的4种旋转状态和每种状态的宽度长度，为方便后续操作，统一用4*4的二维数组存储一个状态，width和length分别存长宽
struct cube{
    int shape[4][4][4];
    int width[4], length[4];
};
//方块的基本信息录入
struct cube T={
    .shape={{0, 1, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
            {1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},{0, 1, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}},
    .width={3, 2, 3, 2},.length={2, 3, 2, 3}
};
struct cube O={
    .shape={{1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
            {1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    .width={2, 2, 2, 2},.length={2, 2, 2, 2}
};
struct cube J={
    .shape={{1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
            {1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},{0, 1, 0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0}},
    .width={3, 2, 3, 2},.length={2, 3, 2, 3}
};
struct cube L={
    .shape={{0, 0, 1, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
            {1, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}},
    .width={3, 2, 3, 2},.length={2, 3, 2, 3}
};
struct cube S={
    .shape={{0, 1, 1, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 0, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0},
            {0, 1, 1, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 0, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}},
    .width={3, 2, 3, 2},.length={2, 3, 2, 3}
};
struct cube Z={
    .shape={{1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},{0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
            {1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},{0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0}},
    .width={3, 2, 3, 2},.length={2, 3, 2, 3}
};
struct cube I={
    .shape={{1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0},
            {1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},{1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    .width={4, 1, 4, 1},.length={1, 4, 1, 4}
};
//找到方块，返回方块对应的指针
struct cube *getcube(char cur_cube){
    struct cube *p;
    if(cur_cube=='T') p=&T;
    if(cur_cube=='O') p=&O;
    if(cur_cube=='J') p=&J;
    if(cur_cube=='L') p=&L;
    if(cur_cube=='S') p=&S;
    if(cur_cube=='Z') p=&Z;
    if(cur_cube=='I') p=&I;
    return p;
}
//检测给定数组的第k行是否被填满
int checkrowfull(int k, int (*aera)[10]){
    for(int i=0;i<10;i++)
        if(*(*(aera+k)+i)==0) return 0;
    return 1;
}
//检测给定数组的第k行是否存在方块
int checkrowexist(int k, int (*aera)[10]){
    for(int i=0;i<10;i++)
        if(*(*(aera+k)+i)==1) return 1;
    return 0;
}
//检测是否能放置，在得到x和y时判断是否会超过边界，此处无需考虑边界问题
int couldplace(char this_cube, struct plan cur_plan, int (*aera)[10]){
    struct cube *p=getcube(this_cube);
    int x=cur_plan.xcoord, y=cur_plan.ycoord, ang=cur_plan.angle;
    for(int i=x;i<x+p->width[ang];i++)
        for(int j=y;j<y+p->length[ang];j++)
            if(*(*(aera+j)+i)==1 && p->shape[ang][j-y][i-x]==1) return 0;
    return 1;
}
//按照策略将方块放置到指定数组
void placecube(char this_cube, struct plan cur_plan, int (*aera)[10]){
    struct cube *p=getcube(this_cube);
    int x=cur_plan.xcoord, y=cur_plan.ycoord, ang=cur_plan.angle;
    for(int i=x;i<x+p->width[ang];i++)
        for(int j=y;j<y+p->length[ang];j++)
            *(*(aera+j)+i)=(p->shape[ang][j-y][i-x]==1?p->shape[ang][j-y][i-x]:*(*(aera+j)+i));
    return;
}
//将给定数组的第k行以上全部下移一行，来实现消除这一行
void move(int k, int (*aera)[10]){
    for(int i=k;i>0;i--)
         for(int j=0;j<10;j++)
            *(*(aera+i)+j)=*(*(aera+i-1)+j);
}
//清除填满的行，并返回消除行数
int eliminate(int (*aera)[10]){
    int cnt=0;
    for(int i=19;i>=0;i--){
        if(checkrowfull(i, aera)){
            move(i, aera);
            cnt++;
            i++;
        }
    }
    return cnt;
}
//检查是否有Y>=15的方块判断游戏是否结束
int check(int (*aera)[10]){
    for(int j=0;j<4;j++)
        if(checkrowexist(j, aera)) return 1;
    return 0;
}
//将playaera数组复制到缓冲区bufferaera
void copy (){
    for(int i=0;i<20;i++)
        for(int j=0;j<10;j++)
            bufferaera[i][j]=playaera[i][j];
}
//方块下落后的高度
int getheight(char this_cube, struct plan this_plan){
    struct cube *p=getcube(this_cube);
    return 20-(this_plan.ycoord);
}
//侵蚀格数=消除的行数*这几行里当前方块的格子数量
int geterosionnumber(){
    int lines=0, cubes=0;
    for(int j=0;j<20;j++){
        if(checkrowfull(j, buffer)){
            lines++;
            for(int i=0;i<10;i++){
                if(playaera[j][i]!=bufferaera[j][i]) cubes++;
            }
        }
    }
    return lines*cubes;
}
//行变换，即每一行的方格填充状态和空状态互相转变的数量，边界视为填充状态
int getrowtransitions(){
    int times=0, pre=1;
    for(int j=0;j<20;j++){
        if(!checkrowexist(j, buffer)){
            times+=2;
            continue;
        }
        pre=1;
        for(int i=0;i<10;i++){
            if(pre!=bufferaera[j][i])times++;
            pre=bufferaera[j][i];
        }
        if(pre!=1) times++;
    }
    return times;
}
//列变换，即每一列的方格填充状态和空状态互相转变的数量，边界视为填充状态
int getcoltransitions(){
    int times=0, pre=0;
    for(int i=0;i<10;i++){
        pre=1;
        for(int j=0;j<20;j++){
            if(pre!=bufferaera[j][i]) times++;
            pre=bufferaera[j][i];
        }
        if(pre!=1) times++;
    }
    return times;
}
//洞，每列中某个方块下面没有方块的空白位置，每个空计数一次
int getholes(){
    int flag=0, holes=0;
    for(int i=0;i<10;i++){
        flag=0;
        for(int j=0;j<20;j++){
            if(bufferaera[j][i]==1) flag=1;
            if(flag==1 && bufferaera[j][i]==0) holes++;
        }
    }
    return holes;
}
//井，指的是某一列中，两边都有方块的连续空格  //此处描述并不准确，实则是从第一个井口往下开始搜索
//返回值为进的深度的连加。若一个井由1个方块组成，则为1若由连续3个组成则和为1+2+3
int getwells(){
	int wells = 0;
	int center, left, right;
	for(int i=0;i<20;i++){
		for(int j=0;j<10;j++){
			center=bufferaera[i][j];
            left=(j==0)?1:bufferaera[i][j-1];
            right=(j==9)?1:bufferaera[i][j+1];
			if(left && right && !center){
				for(int k=i;k<20;k++)
					if(bufferaera[k][j]==0) wells++;
					else break;
			}
		}
	}
	return wells;
}
double calculatevlaue(char this_cube, struct plan this_plan, int (*aera)[10]){
    int erosionnumber, rowtransitions, coltransitions, holes, wells, landingheight;
    erosionnumber=geterosionnumber();
    landingheight=getheight(this_cube, this_plan)-eliminate(aera);
    if(check(aera)) return -10000000;
    rowtransitions=getrowtransitions();
    coltransitions=getcoltransitions();
    holes=getholes();
    wells=getwells();
    this_plan.value=weight[0]*landingheight+weight[1]*erosionnumber+weight[2]*rowtransitions+weight[3]*coltransitions+weight[4]*holes+weight[5]*wells;
    return this_plan.value;
}
//得到当前方块的放置策略,计算权值，权值大者策略更优
struct plan findstrategy(char this_cube){
    struct plan bestplan={0, 0, 0, -10000000}, this_plan;
    struct cube *p=getcube(this_cube);
    for(int k=0;k<4;k++){
        for(int i=0;i<=10-p->width[k];i++){
            for(int j=0;j<=20-p->length[k];j++){
                this_plan.angle=k;this_plan.xcoord=i;this_plan.ycoord=j;
                if(!couldplace(this_cube, this_plan, play)){
                    this_plan.ycoord--;
                    break;
                }
            }
            copy();
            placecube(this_cube, this_plan, buffer);
            this_plan.value=calculatevlaue(this_cube, this_plan, buffer);
            // erosionnumber=geterosionnumber();
            // landingheight=getheight(this_cube, this_plan)-eliminate(buffer);
            // if(check(buffer)) continue;
            // rowtransitions=getrowtransitions();
            // coltransitions=getcoltransitions();
            // holes=getholes();
            // wells=getwells();
            // this_plan.value=weight[0]*landingheight+weight[1]*erosionnumber+weight[2]*rowtransitions+weight[3]*coltransitions+weight[4]*holes+weight[5]*wells;
            if(this_plan.value>bestplan.value){
                bestplan.value=this_plan.value;bestplan.angle=this_plan.angle;
                bestplan.xcoord=this_plan.xcoord;bestplan.ycoord=this_plan.ycoord;
            }
        }
    }
    return bestplan;
}
int main(){
    //clock_t start = clock();
    //freopen("data.in", "r", stdin);
    //freopen("print.out", "w", stdout);
    char cur_cube, next_cube, buffer_cube;
    scanf("%c", &next_cube);
    while(scanf(" %c", &buffer_cube)!=-1){
        if(buffer_cube=='E') return 0;
        cur_cube=next_cube;
        next_cube=buffer_cube;
        struct plan cur_plan=findstrategy(cur_cube);
        placecube(cur_cube, cur_plan, play);
        score+=scores[eliminate(play)];
        if(check(play)) return 0;
        printf("%d %d\n", cur_plan.angle, cur_plan.xcoord);
        fflush(stdout);
        printf("%d\n", score);
        fflush(stdout);
        if(next_cube=='X') return 0;
    }
    //clock_t end = clock();
    //double time_spent = (double)(end - start) / CLOCKS_PER_SEC;
    //printf("Time: %f seconds\n", time_spent);
    return 0;
}