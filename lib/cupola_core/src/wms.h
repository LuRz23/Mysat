// Construction des requêtes d'images EUMETView (WMS GetMap).
#pragma once
#include <cstdint>
#include <string>

namespace cupola {

struct BBox {
  double latMin, lonMin, latMax, lonMax;
};

// Emprise carrée « à l'œil » centrée sur un point : la largeur en longitude est
// élargie de 1/cos(lat) pour que l'image ne soit pas étirée.
BBox squareBBox(double centerLatDeg, double centerLonDeg, double heightDeg);

// Position d'un point dans l'image (origine en haut à gauche). Renvoie false s'il est hors cadre.
bool latLonToPixel(const BBox& box, int sizePx, double latDeg, double lonDeg, int* x, int* y);

// Déplace le centre d'une vue quand le doigt fait glisser l'image de (dxPx, dyPx) :
// tirer l'image vers la droite montre ce qui était à l'ouest. Le centre reste dans la zone
// couverte par le satellite autour de l'Europe.
void panCenter(double* centerLatDeg, double* centerLonDeg, double heightDeg, int sizePx, int dxPx, int dyPx);

// Décalage en pixels à appliquer à une image centrée sur (imageLat, imageLon) pour l'afficher
// comme si elle était centrée sur (wantedLat, wantedLon), en attendant la nouvelle image.
void centerOffsetPx(double imageLatDeg, double imageLonDeg, double wantedLatDeg, double wantedLonDeg,
                    double heightDeg, int sizePx, int* dxPx, int* dyPx);

// Horodatage ISO 8601 aligné sur le pas de 10 min de la couche, `stepsBack` pas en arrière.
std::string wmsTime(int64_t unixSeconds, int stepsBack = 0);

// Vue zoomée (EPSG:4326). `time` vide = dernière image disponible. `format` : "jpeg" ou "png".
std::string wmsUrlBBox(const std::string& layer, const BBox& box, int sizePx, const std::string& time = "",
                       const char* format = "jpeg");

// Même vue, mais servie par GIBS (NASA), qui couvre le globe entier. `date` au format AAAA-MM-JJ,
// vide pour les couches sans date. L'emprise ne doit pas dépasser ±180° de longitude.
std::string gibsUrl(const std::string& layer, const BBox& box, int sizePx, const std::string& date = "");

// « Hublot » : disque terrestre complet en projection orthographique centrée sur (lat 0, lon).
// Demandé en PNG : pour cette projection le serveur ne sait renvoyer que du JPEG progressif,
// que les décodeurs embarqués ne lisent pas. Le fond hors du disque est blanc, à masquer.
// format « png8 » : 256 couleurs, trois fois plus léger que « png » (le serveur ne sert ce disque
// qu'en JPEG progressif, que la carte ne sait pas décoder).
std::string wmsUrlDisk(const std::string& layer, double centerLonDeg, int sizePx, const std::string& time = "",
                       const char* format = "png");

}  // namespace cupola
