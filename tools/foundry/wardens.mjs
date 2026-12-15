import { Cast, Group, black, gold, iron, light, pearl, silver, diamond, save } from './metal.mjs';

// Colourways for the mechanical court: shell, enamel, facet, and accent metal.
const court=[
  [0x52607a,0xa82219,0xffac36,gold], [0x194485,0x39b5e1,0x9effff,silver],
  [0x254f36,0x83a439,0xdbff65,gold], [0xe4cb99,0xaf2541,0xffc77e,gold],
  [0xe6e4d4,0x5eb8c9,0xffed9a,0xe4b862], [0x35324a,0x922034,0xff6c41,0xe6b766],
  [0x264661,0x187f8c,0x5dfbff,0xa1c5ca], [0x452955,0x8e3cb0,0xf29fff,0xdba378],
  [0x7d4526,0x558853,0xb9ff72,0xefbe6d], [0x323841,0x166956,0x7bff95,0xacc689],
  [0x354566,0x256280,0x69f5ff,0x99b3c7]
];
const mirror=(path,s)=>path.map(([x,y])=>[x*s,y]);

function bust(id) {
  const [shell,enamel,gem,trim]=court[id-1];
  const body=new Cast(),head=new Cast(),crown=new Cast(),eyes=new Cast(),model=new Group();
  const robe=[2,5,8].includes(id), beast=[3,7,9].includes(id);
  body.dome(0,-109,0,122,84,68,black);
  body.dome(0,-64,0,75,79,62,enamel,.13,4);
  for(const s of [-1,1]) {
    const side=(p)=>mirror(p,s);
    // Articulated collar, chamfered gorget and individual shoulder guards.
    body.plate(side([[4,-119],[5,-65],[60,0],[109,21],[85,-99],[35,-140]]),0,0,26,48,5,trim);
    body.plate(side([[8,-109],[8,-71],[63,-4],[102,11],[81,-93],[32,-132]]),0,0,32,7,3,enamel,.18,4);
    for(let j=0;j<3;j++) {
      const step=j*21,ext=robe?116:beast?137:145;
      const plate=side([[55,-82],[94,-47],[ext,-53],[ext+9,-93],[115,-124],[78,-135]]);
      body.plate(plate,s*(15-step*.31),step-39,j*13+9,20,5,j===2?trim:iron);
      body.plate(plate.map(([x,y])=>[x*.92,y*.88]),s*(23-step*.31),step-48,j*13+15,14,3,j<2?shell:enamel);
    }
    if(!robe) {
      body.dome(s*104,-59,38,50,29,29,shell,.78,0,-s*.34);
      body.rod([[s*61,-61,51],[s*101,-75,68],[s*150,-64,48]],5,trim);
      body.rod([[s*65,-54,50],[s*102,-68,68],[s*146,-59,51]],1.6,light);
      for(let j=0;j<3;j++)body.dome(s*(90+j*19),-89,53,3.9,3.9,3.9,trim,.85,0,0,10);
    }
    for(let j=0;j<3;j++) {
      const y=-15*j;
      body.plate(side([[0,-137],[70,-96],[95,-85],[80,-119],[0,-163]]),0,y,56-j*5,14,3,j?iron:shell);
      body.rod([[0,-156+y,61-5*j],[s*53,-128+y,61-5*j],[s*79,-113+y,61-5*j]],3,trim);
    }
    for(let j=0;j<3;j++) {
      const d=robe?19:13;
      body.plume([[s*42,-95,47,19],[s*91,-65-j*d,52,13],[s*143,-38-j*d,33,8],
        [s*(robe?175:164),-5-j*22,9,0]],j===0?trim:j===2?enamel:shell,.74);
    }
    if([1,8,11].includes(id))for(let i=0;i<3;i++) {
      const x=94+i*23;
      body.plume([[s*x,-49,34,14],[s*(x+11),-27,32,10],[s*(x+26),15-i*14,9,0]],i===1?trim:shell);
    }
    if(beast||id===6)for(let i=0;i<8;i++) {
      const t=i*5;
      body.plume([[s*(55+t),-47,62-i*3,14],[s*(93+t),-56-t,64-i*3,11],[s*(119+t),-26-2*t,42-i*2,0]],i%2?shell:enamel,.23);
    }
  }
  body.plate(diamond(38,44),0,-118,78,20,6,trim);
  body.plate(diamond(29,35),0,-118,83,9,3,black);
  body.stone(0,-118,88,24,31,gem);
  body.mesh('Raiment',model);

  // Visor origin is at the neck joint. The eye slits sit behind the brow edges.
  head.dome(0,0,5,beast?72:67,85,68,black,.45,0,0,36);
  head.dome(0,35,4,79,71,69,shell,.66,0,0,36);
  for(const s of [-1,1]) {
    const side=p=>mirror(p,s);
    const rim=(path,z,width=3,col=trim)=>head.rod(path.map(([x,y])=>[s*x,y,z]),width,col);
    head.disk(68*s,3,43,23,42,iron,.77,0,20);
    head.ring(68*s,3,44,19,4,trim,.81,32);
    head.disk(68*s,3,47,12,6,enamel,.45,0,20);
    head.bolt(68*s,3,49,7,s*.57);
    const cheek=side([[40,-19],[68,1],[65,-31],[52,-63],[17,-86],[22,-53]]);
    head.plate(cheek,0,0,61,31,4,trim);
    head.plate(cheek.map(([x,y])=>[x*.86,y*.84]),s*6,-6,66,7,2,shell);
    rim([[65,-8],[57,-42],[23,-76]],67,1.6);
    const lid=beast?[[5,4],[28,32],[85,51],[63,16],[14,-2]]:[[0,11],[32,26],[79,42],[61,19],[11,1]];
    head.plate(side(lid),0,0,76,21,4,trim);
    head.plate(side(lid.map(([x,y])=>[x*.78,y*.67])),s*9,8,80,6,2,shell);
    rim([[6,9],[37,18],[72,34]],82,1.5,pearl);
    if(beast||id===11) {
      head.ring(31*s,-4,70,17,4,id===11?silver:trim,.83,36);
      eyes.dome(31*s,-4,70,11,12,8,gem,.1,1);
      head.dome(31*s,-4,78,2.4,8,1,black);
    } else {
      eyes.plate(side([[11,-6],[53,9],[42,-4],[23,-11]]),0,0,74,5,1,gem,.12,1);
      eyes.dome(30*s,-4,75,7,3.2,4,pearl,.2,1,s*.27,12);
    }
    if([1,4,11].includes(id)) {
      head.plate(side([[0,-12],[44,-28],[37,-64],[0,-90]]),0,0,78,24,3,shell);
      for(let i=0;i<3;i++) {
        const x=11+i*10;
        head.plate(side([[x,-31],[x+3,-32],[x+1,-68+6*i],[x-2,-70+6*i]]),0,0,82,5,1,black);
      }
    }
    if(id===11||id===7)head.plume([[s*37,-71,67,9],[s*49,-51,84,8],[s*48,-19,87,0]],pearl);
    if(robe||id===6||id===10) {
      for(let i=0;i<3;i++)head.plume([[s*58,51,21,22],[s*76,-5,26,16],[s*(63+i*10),-63,49,13],
        [s*(96-i*19),-105-i*7,65,0]],i===0?trim:enamel,.38);
    }
  }
  if(beast) {
    head.plate([[0,12],[23,-24],[0,-67],[-23,-24]],0,0,83,22,4,trim);
    head.stone(0,-29,89,21,42,0xffcd77);
    for(let i=-3;i<=3;i++)head.plume([[i*13,-50,49,13],[i*15,-73,56,12],[i*17,-111+Math.abs(i)*12,56,0]],i%2?enamel:trim,.46);
  } else if(robe||id===6||id===10) {
    for(let i=0;i<4;i++)head.plume([[-51,-26-9*i,55,9],[0,-41-i*12,70,15],[54,-23-i*10,56,6]],i===3?trim:enamel,.27);
  }
  head.plate([[0,48],[16,15],[0,-46],[-16,15]],0,0,85,17,3,trim);
  head.stone(0,11,86,9,28,light);
  head.plate(diamond(24,34),0,47,78,28,3,trim);
  head.stone(0,47,82,16,26,gem);
  const joint=head.mesh('Mask',model,0,27,6);
  eyes.mesh('Gaze',joint);

  for(const s of [-1,1]) {
    const plume=(path,col,m=.75)=>crown.plume(path.map(([x,...p])=>[s*x,...p]),col,m);
    switch(id) {
      case 1: // Bull horns, segmented ferrules and a swept garnet crest.
        plume([[49,28,1,31],[92,41,17,28],[125,66,16,20],[139,109,9,11],[134,149,-5,0]],pearl);
        plume([[54,27,0,36],[79,35,14,34],[95,43,18,30]],trim);
        for(let j=0;j<3;j++)plume([[8,40,-j*8,23],[20+j*8,90,2-j*13,25],[13+j*16,130-j*4,-21,16],
          [3+j*27,167-j*14,-62,0]],j===0?0xd63518:enamel,.22);
        break;
      case 2:
        for(let j=0;j<4;j++)crown.stone(s*(38+j*23),93-j*18,2,19,78-j*8,j%2?gem:enamel,-s*(.16+j*.22));
        plume([[15,34,44,17],[70,79,51,14],[82,154,15,0]],trim);break;
      case 3:case 4:case 5:
        for(let j=0;j<6;j++)plume([[44,17-j*7,-4,19],[82,47-j*12,6,19],[112+j*2,78-j*14,5,10],
          [117+j*7,145-j*22+(id===3?-32:0),-6,0]],j%2?trim:id===4?pearl:enamel);
        if(id===3)plume([[9,43,43,24],[45,88,49,19],[70,139,3,0]],shell);
        if(id===4)plume([[12,63,25,27],[28,118,24,20],[14,162,-4,0]],enamel,.37);
        if(id===5&&s===1)crown.ring(0,45,-35,112,5,trim,.85,100);
        break;
      case 6:
        plume([[61,-1,6,25],[71,71,24,30],[51,98,19,14],[8,129,3,0]],enamel,.24);
        plume([[52,34,5,22],[81,86,19,18],[104,119,0,0]],black);
        plume([[51,75,8,21],[16,109,-4,28],[-30,119,-7,18],[-101,83,-21,0]],enamel,.3);break;
      case 7:
        for(let j=0;j<5;j++)plume([[56,0,8,11],[80,55,3,14],[32+24*j,156-14*j,-23,0]],j%2?enamel:silver);
        crown.ring(s*85,0,10,42,5,trim,.85,48);break;
      case 8:case 10:
        plume([[60,32,15,28],[112,39,-6,31],[132,96,-4,23],[95,131,13,13],
          [id===8?56:78,id===8?111:170,25,0]],id===8?shell:iron);
        plume([[57,49,4,19],[84,93,-6,17],[67,150,-31,0]],trim);
        if(id===10)plume([[24,19,33,19],[93,35,32,13],[161,74,7,0]],gem);break;
      case 9:
        plume([[47,28,5,23],[105,61,-13,16],[127,107,-12,12],[164,133,-18,0]],trim);
        for(let j=0;j<3;j++)plume([[81+18*j,52+j*16,-9,13],[84+j*14,100+j*6,0,9],[61+j*24,157-j*4,-8,0]],trim);
        for(let j=0;j<3;j++)plume([[51,-5,3,14],[83+j*12,13-j*16,11,17],[121+j*15,55-j*24,0,0]],enamel,.18);break;
      case 11:
        for(let j=0;j<3;j++)plume([[45+j*8,14,9,23],[56+j*27,55-j*12,8,18],[71+j*29,157-23*j,-6,0]],j===1?trim:shell);
        if(s===1)crown.stone(0,110,19,19,73,gem);break;
    }
    plume([[2,26,63,10],[34,63,55,9],[55,96,2,0]],trim);
  }
  crown.mesh('Crest',joint);
  return model;
}

for(let id=1;id<=court.length;id++)await save(bust(id),`Warden${id}`);
