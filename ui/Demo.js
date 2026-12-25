.pragma library
const albums=["Les heures rouges","Estuaire","Rituel","Violet Radio","Canopée","After Hours","Tango lunaire","Ondes courtes","Mirage","Le Grand Bleu","Solaire","Transmission"]
const artists=["Alma Rivière","Maison Nord","Pacific Club","Cassia","Les Sylves","June Park","Nina Serra","Orbite","Alio","Horizon","Sana","Modulor"]
const songs=["À contre-jour","Équinoxe","La dernière plage","Loin des villes","La chambre claire","Midnight Drive","Sur la route","Petite comète","Soleil levant","Récif","Cendres","Station 12"]
const playlists=["Fin de journée","Électronique douce","En boucle","Routes de nuit","Un dimanche"]
function make(kind,i){
 const n=i%12
 const title=({album:albums,artist:artists,track:songs,playlist:playlists})[kind][n]
 return {title,kind,key:kind+i,artist:kind==="artist"?"":kind==="playlist"?"Sillage":artists[n],
    artists:kind==="artist"||kind==="playlist"?[]:[{title:artists[n],key:"artist"+n,kind:"artist"}],
    album:kind==="track"?make("album",n):null,art:"qrc:/assets/art/"+n+".jpg",duration:192+(i*29)%137,year:2026-n%5,
    version:kind==="track"&&n===9?"Live":""}
}
function list(k){
 const kind=k.slice(0,-1)
 return Array.from({length:kind==="playlist"?5:12},(_,i)=>make(kind,i))
}
// Items by their title, then the work of the first artist among them.
function search(query){
 const needle=query.toLowerCase()
 const found=list("albums").concat(list("tracks"),list("artists"),list("playlists"))
   .filter(item=>item.title.toLowerCase().includes(needle))
 const artist=found.find(item=>item.kind==="artist")
 return found.concat(artist?discography(artist).filter(item=>!found.some(other=>other.key===item.key)):[])
}
function place(item){
 return parseInt(String(item.key||"").replace(/\D+/g,""))||0
}
function detail(item){
 const start=place(item)
 if(item.kind==="artist")
  return discography(item)
 // It plays when the demo starts, with two songs behind.
 if(item.key==="playlist0")
  return [10,11].map(n=>make("track",n)).concat(list("tracks"))
 return Array.from({length:9},(_,i)=>{
  const t=make("track",(start+i)%12)
  if(item.kind==="album"){
   t.album=make("album",start)
   t.art=item.art||t.album.art
   t.artist=item.artist||t.album.artist
   t.artists=item.artists||t.album.artists
  }
  return t
 })
}
// The songs of an artist, then albums, shorter releases and compilations, from the newest to the oldest.
function discography(artist){
 const start=place(artist)
 const own={artist:artist.title,artists:[{title:artist.title,key:artist.key,kind:"artist"}]}
 const release=(shift,copy,rest)=>Object.assign(make("album",(start+shift)%12+12*copy),own,rest)
 const long=[0,3,7,2,6,9].map((shift,i)=>release(shift,0,{albumType:"album",year:2025-2*i}))
 Object.assign(long[3],{title:long[4].title,art:long[4].art,version:"Deluxe Edition"})
 const brief=[8,4,1,10,5,11,2,9,3].map((shift,i)=>release(shift,1,{title:songs[(start+shift+5)%12],
  albumType:i%4?"single":"ep",year:2026-Math.floor((i+1)/2)}))
 brief[0].releaseDate="2026-11-12"
 const gathered=["Rétrospective","Raretés et faces B"].map((title,i)=>release(6+5*i,2,{title,albumType:"compilation",year:2024-5*i}))
 const from=[long[0],brief[0],long[1],long[0],long[2],long[1],long[0],long[3],long[1],brief[1],long[4],long[5]]
 return from.map((album,i)=>Object.assign(make("track",(start+i)%12),own,{album,art:album.art,year:album.year,popular:i<10}))
  .concat(long,brief,gathered)
}
const outputs=[{id:"living-room",name:"Salon"},{id:"kitchen",name:"Cuisine"},{id:"office",name:"Bureau"}]
function similar(artist){
 return [8,7,1,5,2,0,3,9,6,10,4,11].map(n=>make("artist",n)).filter(other=>other.key!==artist.key)
}
// What the page of an item adds to the row that opened it. One demo artist has a wide picture, as
// some sources give one.
function profile(item){
 if(item.kind==="album"){
  const album=make("album",place(item))
  return {art:item.art||album.art,artist:item.artist||album.artist,artists:item.artists||album.artists,
   year:item.year||album.year}
 }
 if(item.kind!=="artist")
  return {}
 return {art:item.art||make("artist",place(item)).art,genres:["Électronique","Synthpop"],formed:2016,
  wideArt:place(item)===3?"qrc:/assets/art/3.jpg":"",
  biography:"Duo formé à Nantes, "+item.title+" compose une musique électronique jouée en direct, entre nappes "
   +"analogiques et batterie acoustique. Leur premier album a été enregistré en neuf nuits dans un ancien cinéma. "
   +"Texte de démonstration."}
}
// Synthetic lyrics written for the demo. They exercise timing, a gap and background vocals.
function lyrics(track){
 const stamp=s=>"["+String(Math.floor(s/60)).padStart(2,"0")+":"+(s%60).toFixed(2).padStart(5,"0")+"]"
 const lines=[[0,""],[14.2,"Le jour se lève sur "+(track.title||"Sillage")],[20.8,"Les rues gardent nos pas d’hier"],
  [27.5,"On garde le rythme, le cœur ouvert"],[34.1,"Et la ville répond tout bas"],[41,""],
  [49.6,"Rien que des mots écrits pour la démo"],[55.3,"Une ligne suit la lecture"],
  [61,"Pas de chronomètre à part"],[-1,"[bg: (tout bas, en écho)]"],[67.4,"Juste le temps de la chanson"],
  [74,""],[88.5,"Dernier couplet, dernière note"],[95,"Le sillage reste derrière nous"],[102,""]]
 return lines.map(([s,text])=>s<0?text:stamp(s)+text).join("\n")
}
// Synthetic analysis for the demo. The envelope is generated, not measured from any audio.
function analysis(track){
 const seed=(parseInt(String(track.key||"").replace(/\D/g,""))||0)%12
 const keys=["A minor","F# minor","C major","Bb major","E minor","D major"]
 const energy=[]
 for(let i=0;i<600;i++){
  const t=i/600
  const sections=0.55+0.35*Math.sin(t*Math.PI*(3+seed%3))
  const pulse=0.5+0.5*Math.abs(Math.sin(i*0.9+seed))
  const fade=Math.min(1,t*12,(1-t)*10)
  energy.push(Math.max(0,Math.min(1,sections*pulse*fade)))
 }
 return {energy:energy,bpm:[118,96.5,124,88,140,102][seed%6],key:keys[seed%keys.length]}
}
// Editions shown on the demo track page. They describe no real service or file.
function sources(track){
 const seed=(parseInt(String(track.key||"").replace(/\D/g,""))||0)%3
 return [{provider:"Bibliothèque de démonstration",format:"flac",sampleRate:[44100,48000,96000][seed],bitDepth:seed?24:16,bitRate:0,lossless:true,available:true},
  {provider:"Service de démonstration",format:"aac",sampleRate:0,bitDepth:0,bitRate:256,lossless:false,available:seed!==2}]
}
// Invented people for the demo song page.
function credits(track){
 const name=track.artist||"Sillage"
 return [{name:name,group:"performing",roles:["Lead vocals","Guitar"]},{name:"Iris Valmont",group:"performing",roles:["Background vocals"]},
  {name:name,group:"writing",roles:["Lyricist"]},{name:"Marek Olin",group:"writing",roles:["Composer","Arranger"]},
  {name:"Marek Olin",group:"production",roles:["Producer"]},{name:"Dana Petit",group:"production",roles:["Mixing engineer"]}]
}
function albumsOf(track){
 const own=track.album?.key?parseInt(String(track.album.key).slice(5)):0
 return [make("album",own),make("album",(own+5)%12)]
}
// Demo shelves: the library shelves and one heterogeneous shelf of playable stations.
const stations=["Radio Estuaire","Ondes de nuit","Station Solaire","Canal Pacifique","Fréquence Nord"]
function home(playlists){
 const library=(id,title,layout)=>({id,title,subtitle:"Bibliothèque de démonstration",layout,more:id,items:list(id)})
 return [
  {id:"stations",title:"Stations",subtitle:"Flux en continu",origin:"Démonstration",layout:"row",
   items:stations.map((title,i)=>({key:"station"+i,title,kind:i%2?"radio":"station",artist:"",artists:[],
     art:"qrc:/assets/art/"+((i*5+3)%12)+".jpg",browsable:false}))},
  library("albums","Albums","row"),
  Object.assign(library("playlists","Playlists","row"),playlists?{items:playlists}:{}),
  library("artists","Artistes","row"),
  library("tracks","Morceaux","list")
 ]
}
