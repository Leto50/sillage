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
    album:kind==="track"?{title:albums[n],key:"album"+n,kind:"album"}:null,art:"qrc:/assets/art/"+n+".jpg",duration:192+(i*29)%137,year:2026-n%5}
}
function list(k){
 const kind=k.slice(0,-1)
 return Array.from({length:kind==="playlist"?5:12},(_,i)=>make(kind,i))
}
function search(query){
 const needle=query.toLowerCase()
 return list("albums").concat(list("tracks"),list("artists"),list("playlists"))
   .filter(item=>item.title.toLowerCase().includes(needle))
}
function detail(item){
 const start=parseInt(item.key.replace(/\D+/g,""))||0
 return Array.from({length:9},(_,i)=>{
 const t=make("track",(start+i)%12)
 if (item.kind === "album") {
  t.album = make("album", start)
  t.art = item.art || t.album.art
  t.artist = t.album.artist
  t.artists = t.album.artists
 } else if (item.kind === "artist") {
  t.art = item.art || t.art
  t.artist = item.title
  t.artists = [{title: item.title, key: item.key, kind: "artist"}]
 }
 return t
 })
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
// Demo shelves: the library shelves and one heterogeneous shelf of playable stations.
const stations=["Radio Estuaire","Ondes de nuit","Station Solaire","Canal Pacifique","Fréquence Nord"]
function home(){
 const library=(id,title,layout)=>({id,title,subtitle:"Bibliothèque de démonstration",layout,more:id,items:list(id)})
 return [
  {id:"stations",title:"Stations",subtitle:"Flux en continu",origin:"Démonstration",layout:"row",
   items:stations.map((title,i)=>({key:"station"+i,title,kind:i%2?"radio":"station",artist:"",artists:[],
     art:"qrc:/assets/art/"+((i*5+3)%12)+".jpg",browsable:false}))},
  library("albums","Albums","row"),
  library("playlists","Playlists","row"),
  library("artists","Artistes","row"),
  library("tracks","Morceaux","list")
 ]
}
