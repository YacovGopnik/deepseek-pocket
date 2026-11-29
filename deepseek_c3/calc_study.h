// Interactive numerical study on a user-selected finite interval.
void studyFunction() {
  static String formula = "y=kx+b";
  static double left=-5, right=5, point=0;
  auto field = [&](const char* name, double& value) {
    bool ok=false;
    String input=editText(name,false,40,fromStd(calc::format(value)),&ok);
    if (!ok) return;
    calc::Err error;
    double candidate=calcP.eval(toStd(input),error);
    if (error==calc::E_NONE && isfinite(candidate)) value=candidate;
    else viewAnswer("Ошибка в числе",C_RED);
  };
  for (;;) {
    int action=choiceScreen(formula,{"Формула","Параметры","Отрезок","Графики y и y'","Производная в точке","Предел в точке","Экстремумы и знаки","Назад"});
    if (action<0 || action==7) return;
    if (action==0) {
      bool ok=false;
      String next=editText("Например y=ax^2+bx+c",false,120,formula,&ok);
      if (ok && next.length()) formula=next;
      continue;
    }
    if (action==1) {
      int i=choiceScreen("Параметры",{"a","b","c","k","y","Назад"});
      double* values[]={&calcP.a,&calcP.b,&calcP.c,&calcP.k,&calcP.y};
      const char* names[]={"a","b","c","k","y"};
      if (i>=0 && i<5) field(names[i],*values[i]);
      continue;
    }
    if (action==2) {
      double lo=left, hi=right;
      field("От x",lo); field("До x",hi);
      if (lo<hi && isfinite(hi-lo)) {left=lo; right=hi;}
      else viewAnswer("Левая граница должна быть меньше правой",C_RED);
      continue;
    }
    String expression=formula;
    expression.replace(" ","");
    if (expression.startsWith("y=")) expression.remove(0,2);
    std::string fn=toStd(expression);
    auto f=[&](double x) {
      calc::Err e;
      double v=calcP.evalAt(fn,x,e);
      return e==calc::E_NONE?v:double(NAN);
    };
    calc::Err syntax;
    calcP.evalAt(fn,point,syntax);
    if (syntax==calc::E_SYNTAX || fn.empty() || fn.find('=')!=std::string::npos) {
      viewAnswer("Проверьте запись функции",C_RED); continue;
    }
    auto derivative=[&](double x) {
      double h=1e-6*std::max(1.0,fabs(x)), center=f(x);
      double l=(center-f(x-h))/h, r=(f(x+h)-center)/h;
      return fabs(l-r)<0.001*(1+fabs(l)+fabs(r))?(l+r)/2:double(NAN);
    };
    auto fmt=[](double v) {return isfinite(v)?fromStd(calc::format(v)):String("--");};
    if (action==4 || action==5) {
      field("Точка x",point);
      if (action==4) viewAnswer("y'("+fmt(point)+") ~ "+fmt(derivative(point)),C_WHITE);
      else {
        auto limit=[&](int dir) {
          double h=1e-4*std::max(1.0,fabs(point))*dir;
          double a=f(point+h), b=f(point+h/10), c=f(point+h/100);
          if (isfinite(a) && isfinite(b) && isfinite(c)) {
            if (fabs(c-b)<1e-4*(1+fabs(c)) && fabs(b-a)<0.01*(1+fabs(b))) return c;
            if (a*b>0 && b*c>0 && fabs(b)>5*fabs(a) && fabs(c)>5*fabs(b)) return copysign(double(INFINITY),c);
          }
          return double(NAN);
        };
        auto show=[&](double v){return isinf(v)?String(v>0?"+inf":"-inf"):fmt(v);};
        double l=limit(-1),r=limit(1);
        bool agree=(l==r || (isfinite(l)&&isfinite(r)&&fabs(l-r)<1e-4*(1+fabs(l))));
        viewAnswer("Оценка при x -> "+fmt(point)+"\nСлева: "+show(l)+"\nСправа: "+show(r)+"\nПредел: "+(agree?show(r):String("не установлен")),C_WHITE);
      }
      continue;
    }
    const int n=239;
    double step=(right-left)/n;
    if (action==3) {
      std::vector<double> y(n+1),d(n+1);
      double low=0, high=0;
      for(int i=0;i<=n;i++){
        double x=left+i*step;
        y[i]=f(x); d[i]=derivative(x);
        for(double v:{y[i],d[i]}) if(isfinite(v)){low=std::min(low,v);high=std::max(high,v);}
      }
      if(high==low){high+=1;low-=1;}
      auto py=[&](double v){return 185-int(170*((v-low)/(high-low)));};
      tft.fillScreen(C_BLACK);
      tft.drawFastHLine(0,py(0),240,C_GRAY);
      if(left<=0 && right>=0)tft.drawFastVLine(int(-left/step),15,171,C_GRAY);
      auto curve=[&](const std::vector<double>& values,uint16_t color){
        for(int i=0;i<=n;i++) if(isfinite(values[i])){
          int p=py(values[i]);
          if(i && isfinite(values[i-1]) && abs(p-py(values[i-1]))<90)tft.drawLine(i-1,py(values[i-1]),i,p,color);
          else tft.drawPixel(i,p,color);
        }
      };
      curve(y,C_YELLOW);curve(d,0x07FF);
      SmallFont small;
      drawUtf8("y",2,191,C_YELLOW,C_BLACK);drawUtf8("y'",42,191,0x07FF,C_BLACK);
      String axis="x: "+fmt(left)+" ... "+fmt(right);
      drawUtf8(axis.c_str(),2,216,C_WHITE,C_BLACK);
      while(btnEvent()==EV_NONE) delay(5);
      continue;
    }
    String report="Численно на ["+fmt(left)+", "+fmt(right)+"]\n";
    double best=NAN,bestX=left;
    int lastSign=9, count=0, trend=0;
    double trendX=left;
    for(int i=0;i<=n;i++){
      double x=left+i*step,v=f(x);
      auto consider=[&](double xx,double yy){if(isfinite(yy)&&(!isfinite(best)||yy>best)){best=yy;bestX=xx;}};
      consider(x,v);
      double slope=derivative(x);
      int sign=!isfinite(slope)?2:(slope>1e-9?1:(slope< -1e-9?-1:0));
      if(sign!=lastSign && count<32){
        double boundary=x;
        if(i && sign*trend==-1){
          double lo=trendX,hi=x;
          for(int j=0;j<30;j++){double m=(lo+hi)/2,s=derivative(m);
            if(!isfinite(s)){lo=hi=m;break;}
            if((s>0)==(trend>0))lo=m;else hi=m;
          }
          boundary=(lo+hi)/2;
          double value=f(boundary);
          if(isfinite(value) && fabs(value-f(boundary+step*1e-5))<0.01*(1+fabs(value))){
            report+=String(trend>0?"max ":"min ")+fmt(boundary)+", "+fmt(value)+"\n";
            consider(boundary,value);
          }
        }
        report+="x~"+fmt(boundary)+" y': "+String(sign==2?"?":sign>0?"+":sign<0?"-":"0")+"\n";
        count++;
      }
      lastSign=sign;
      if(sign==1 || sign==-1){trend=sign; trendX=x;} else if(sign==2) trend=0;
    }
    viewAnswer("Наибольшее среди проверенных: "+fmt(best)+" при x="+fmt(bestX)+"\n"+report,C_WHITE);
  }
}
