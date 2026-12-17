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
 const start=parseInt(item.key.slice(item.kind.length))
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
