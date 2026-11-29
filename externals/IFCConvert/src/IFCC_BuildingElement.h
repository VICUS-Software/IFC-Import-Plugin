#ifndef IFCC_BuildingElementH
#define IFCC_BuildingElementH


#include <ifcpp/IFC4X3/include/IfcElement.h>
#include <ifcpp/IFC4X3/include/IfcWall.h>
#include <ifcpp/IFC4X3/include/IfcOpeningElement.h>
#include <ifcpp/IFC4X3/include/IfcWindow.h>
#include <ifcpp/IFC4X3/include/IfcWindowTypeEnum.h>
#include <ifcpp/IFC4X3/include/IfcDoor.h>
#include <ifcpp/IFC4X3/include/IfcDoorTypeEnum.h>
#include <ifcpp/IFC4X3/include/IfcDoorStyleConstructionEnum.h>
#include <ifcpp/IFC4X3/include/IfcDoorTypeOperationEnum.h>
#include <ifcpp/IFC4X3/include/IfcWindowTypePartitioningEnum.h>
#include <ifcpp/IFC4X3/include/IfcWallTypeEnum.h>
#include <ifcpp/IFC4X3/include/IfcWallType.h>
#include <ifcpp/IFC4X3/include/IfcBuildingElementPart.h>

#include <QColor>

#include <VICUS_ShadingObject.h>

#include "IFCC_GeometryInputData.h"
#include "IFCC_Types.h"
#include "IFCC_Surface.h"
#include "IFCC_Opening.h"
#include "IFCC_EntityBase.h"
#include "IFCC_Property.h"
#include "IFCC_ConvertOptions.h"

namespace IFCC {

/*! Class represents a building element. This can be each element in a building.
	The main elements are construction elements (wall, slab ...) and opening elements (window, door, ...).
*/
class BuildingElement : public EntityBase
{
public:
	/*! Internal structure which holds properties for opening elements like a window or a door.*/
	struct OpeningProperties {
		bool						m_isWindow = false;		///< Is it a window
		bool						m_isDoor = false;		///< is it a door
		int							m_id = -1;				///< internal id
		/*! Vector of ids for construction which contains the current opening.*/
		std::vector<int>			m_usedInConstructionIds;
		/*! Thicknesses of all constructions which contains the current opening.
			Should have the same size as m_usedInConstructionIds.
		*/
		std::vector<double>			m_constructionThicknesses;
		std::string					m_typeName;					///< Name of the opening type
		// window properties
		double						m_windowHeight = 0;
		double						m_windowWidth = 0;
		std::string					m_windowUserDefinedPartitionType;	///< Type name of a user defined window.
		std::vector<std::string>	m_windowConstructionTypes;			///< Construction type names for the window
		/*! Window type enum. Following is possible:
			\li ENUM_WINDOW
			\li ENUM_SKYLIGHT
			\li ENUM_LIGHTDOME
			\li ENUM_USERDEFINED
			\li ENUM_NOTDEFINED
		*/
		IFC4X3::IfcWindowTypeEnum::IfcWindowTypeEnumEnum m_windowType = IFC4X3::IfcWindowTypeEnum::ENUM_NOTDEFINED;
		/*! Window partition type enum. Following is possible:
			\li ENUM_SINGLE_PANEL,
			\li ENUM_DOUBLE_PANEL_VERTICAL,
			\li ENUM_DOUBLE_PANEL_HORIZONTAL,
			\li ENUM_TRIPLE_PANEL_VERTICAL,
			\li ENUM_TRIPLE_PANEL_BOTTOM,
			\li ENUM_TRIPLE_PANEL_TOP,
			\li ENUM_TRIPLE_PANEL_LEFT,
			\li ENUM_TRIPLE_PANEL_RIGHT,
			\li ENUM_TRIPLE_PANEL_HORIZONTAL,
			\li ENUM_USERDEFINED,
			\li ENUM_NOTDEFINED
		*/
		IFC4X3::IfcWindowTypePartitioningEnum::IfcWindowTypePartitioningEnumEnum m_windowPartitionType =
				IFC4X3::IfcWindowTypePartitioningEnum::ENUM_NOTDEFINED;
		// Door properties
		double						m_doorHeight;
		double						m_doorWidth;
		/*! Door type enum. Following is possible:
			\li ENUM_DOOR,
			\li ENUM_GATE,
			\li ENUM_TRAPDOOR,
			\li ENUM_USERDEFINED,
			\li ENUM_NOTDEFINED
		*/

		IFC4X3::IfcDoorTypeEnum::IfcDoorTypeEnumEnum	m_doorType;
		/*! Door operation type enum. Following is possible:
			\li ENUM_SINGLE_SWING_LEFT,
			\li ENUM_SINGLE_SWING_RIGHT,
			\li ENUM_DOUBLE_DOOR_SINGLE_SWING,
			\li ENUM_DOUBLE_DOOR_SINGLE_SWING_OPPOSITE_LEFT,
			\li ENUM_DOUBLE_DOOR_SINGLE_SWING_OPPOSITE_RIGHT,
			\li ENUM_DOUBLE_SWING_LEFT,
			\li ENUM_DOUBLE_SWING_RIGHT,
			\li ENUM_DOUBLE_DOOR_DOUBLE_SWING,
			\li ENUM_SLIDING_TO_LEFT,
			\li ENUM_SLIDING_TO_RIGHT,
			\li ENUM_DOUBLE_DOOR_SLIDING,
			\li ENUM_FOLDING_TO_LEFT,
			\li ENUM_FOLDING_TO_RIGHT,
			\li ENUM_DOUBLE_DOOR_FOLDING,
			\li ENUM_REVOLVING,
			\li ENUM_ROLLINGUP,
			\li ENUM_SWING_FIXED_LEFT,
			\li ENUM_SWING_FIXED_RIGHT,
			\li ENUM_USERDEFINED,
			\li ENUM_NOTDEFINED
		*/
		IFC4X3::IfcDoorTypeOperationEnum::IfcDoorTypeOperationEnumEnum	m_doorOperationType;

		/*! Door operation type enum. Following is possible:
			\li ENUM_ALUMINIUM,
			\li ENUM_ALUMINIUM_PLASTIC,
			\li ENUM_ALUMINIUM_WOOD,
			\li ENUM_HIGH_GRADE_STEEL,
			\li ENUM_PLASTIC,
			\li ENUM_STEEL,
			\li ENUM_WOOD,
			\li ENUM_USERDEFINED,
			\li ENUM_NOTDEFINED
		*/
		IFC4X3::IfcDoorStyleConstructionEnum::IfcDoorStyleConstructionEnumEnum	m_doorStyleConstructionType;

		/*! Name of the user defined operation type.*/
		std::string					m_doorUserDefinedOperationType;
	};

	struct WallProperties {
		void update(std::shared_ptr<IFC4X3::IfcWall>& ifcWall);

		IFC4X3::IfcWallTypeEnum::IfcWallTypeEnumEnum	m_wallType = IFC4X3::IfcWallTypeEnum::ENUM_USERDEFINED;
	};

	/*! Standard constructor.
		\param id Unique id for using in project.
	*/
	explicit BuildingElement(int id);

	/*! Initialise building element from a IFC building element object.
		It set a name and fills the original storey vector.
		\param ifcElement Original IFC building element
		\param type type from ObjectTypes evaluated from concrete IFC class type
		\param lengthFactor Factor for converting model length units into [m]
			(e.g. 0.001 for mm-based IFC files). Applied to IfcMaterialLayer
			thicknesses, which are stored in project units in the IFC file.
	*/
	bool set(std::shared_ptr<IFC4X3::IfcElement> ifcElement, BuildingElementTypes type, double lengthFactor = 1.0);

	/*! get and transform geometry and set first opening properties.
		\param Shape data of a building element.
	*/
	void update(std::shared_ptr<ProductShapeData> productShape, std::vector<Opening>& openings, std::vector<ConvertError>& errors, const ConvertOptions& convertOptions);

	/*! Collect the shapes of existingbuilding element parts.*/
	void getShapeOfParts(const std::vector<std::shared_ptr<ProductShapeData>>& partsShapevect, std::vector<ConvertError>& errors);

	/*! Only for opening constructions.
		Set also the ids for construction which contains opening elements
		Must be called after update().
		\param openings All openings in the project
	*/
	void setContainingElements(const std::vector<Opening>& openings);

	/*! Only for opening constructions.
		Fills vector of thicknesses of containing constructions.
		Must be called after update() and setContainingElements().
		\param elements All construction building elements in the project
	*/
	void setContainedConstructionThickesses(const std::vector<std::shared_ptr<BuildingElement>>& elements);

	/*! Return the internal surface vector.*/
	const std::vector<Surface>& surfaces() const;

	/*! Return the possible thickness of a building object.
		It evaluates the thicknes by search for the minimum distance betwee two parallel surfaces of this building element.
		This works only correctly for construction elements.
	*/
	double	thickness() const;

	/*! It returns the area of the bounding rect if this element is a opening element.
		If its a construction element it will return 0.
	*/
	double openingArea() const;

	/*! Geometric center (AABB midpoint) of the element geometry in world coordinates [m].
		Uses the polygonal surfaces when available, otherwise falls back to the raw
		carve mesh — broken window geometries (WSHH revolved arches) often fail polygon
		extraction but still carry a valid mesh.
		\return False if no geometry exists at all (center is left unchanged).
	*/
	bool geometricCenter(IBKMK::Vector3D& center) const;

	/*! Like geometricCenter(), but only from real geometry (surfaces or original mesh) —
		never falls back to the placement point. Representation-less products carry an
		unresolved (identity) placement, so their placement point is a bogus (0,0,0). */
	bool hasGeometricCenterFromGeometry(IBKMK::Vector3D& center) const;

	/*! Returns true if the element can be used as subsurface component (opening element).*/
	bool isSubSurfaceComponent() const {
		return m_subSurfaceComponent;
	}

	/*! Returns true if the element can be used as surface component (construction element).*/
	bool isSurfaceComponent() const {
		return m_surfaceComponent;
	}

	/*! Returns true if the element is wether surface nor subsurface component (virtual element, furniture, building system, ...).*/
	bool isOtherComponent() const {
		return !m_surfaceComponent && !m_subSurfaceComponent;
	}

	/*! Thermal transmittance (U-value) in [W/m2K] pulled from the IFC Pset (0 if unset). */
	double thermalTransmittance() const {
		return m_thermalTransmittance;
	}

	/*! Read-only access to the full property set map (Pset → property-name → Property). */
	const std::map<std::string, std::map<std::string, Property>>& propertyMap() const {
		return m_propertyMap;
	}

	/*! Return type of the building element.*/
	BuildingElementTypes type() const {
		return m_type;
	}

	/*! Original IFC appearance/style color of this element (invalid QColor if the IFC
		model carries no color for it). Filled in update() from the product shape appearances. */
	QColor color() const {
		return m_color;
	}

	/*! Return true if this building element aggregates one or more layered
		IfcBuildingElementPart children (used by createSpaceBoundaries_2 to skip
		walls whose parts will be matched instead).*/
	/*! Return the aggregated IfcBuildingElementPart children (layered walls,
		composite windows/doors whose geometry lives in parts). */
	const std::vector<std::shared_ptr<IFC4X3::IfcBuildingElementPart>>& elementParts() const {
		return m_hasElementParts;
	}

	bool hasElementParts() const {
		return !m_hasElementParts.empty();
	}

	/*! Return true if the element is decomposed into other objects by IfcRelAggregates (e.g. an IfcRoof made of
		IfcSlab objects). The geometry of such an element is usually given by its parts.*/
	bool isDecomposed() const {
		return m_isDecomposed;
	}

	/*! Write the building element in vicus xml format including surfaces.
		\param parent Parent xml node
	*/
	TiXmlElement * writeXML(TiXmlElement * parent, const ConvertOptions& convertOptions) const;

	/*! Build a VICUS::ShadingObject from this building element.
		All valid surfaces in m_surfaces are converted to VICUS::Surface and stored in the
		returned shading object. The shading object uses the element id and name.
		\return ShadingObject with m_id == INVALID_ID if no valid surfaces exist.
	*/
	VICUS::ShadingObject getVicusShadingObject(const ConvertOptions& options) const;

	/*! Appends this element's faces with its contained window/door openings cut out as
		holes, as an indexed triangle mesh (for the VicIFC raw-geometry export). Uses cheap
		2D triangulation-with-holes (no 3D CSG): each face gets the contained openings
		projected on as subsurfaces, then VICUS triangulates the face with the holes cut out.
		\param openingById Lookup from opening id to Opening (for this element's contained openings).
		\param options Convert options (surface validation thresholds).
		\param vertexes/normals/indices Appended indexed triangle mesh (global CRS, [m]). */
	void appendMeshWithOpenings(const std::map<int, const Opening*>& openingById,
								const ConvertOptions& options,
								std::vector<IBKMK::Vector3D>& vertexes,
								std::vector<IBKMK::Vector3D>& normals,
								std::vector<unsigned int>& indices) const;

	/*! Vector of thickness and name for the layers of this element.*/
	std::vector<std::pair<double,std::string>>							m_materialLayers;
	/*! Vector of material property maps with the same order as the layers vector.*/
	std::vector<std::map<std::string,std::map<std::string,Property>>>	m_materialPropertyMap;
	/*! This building element is used from the openings given by their ids.
		That means it must be a opening element (window or door).*/
	std::vector<int>													m_usedFromOpenings;
	/*! Vector of opening ids which are contained in this building element.
		Its only filled if this is a construction element.*/
	std::vector<int>													m_containedOpenings;
	/*! Id of the element construction. It is used to generate component instances.*/
	int																	m_constructionId;
	/*! Contains additional properties only for opening elements.*/
	OpeningProperties													m_openingProperties;
	/*! Contains additional properties only for walls.*/
	WallProperties														m_wallProperties;
	/*! Smallest distance between two parallel surfaces of this element in [m].
		Used in order to evaluate element thickness if no material layers are given.
		Negative if no parallel surface pair exists.
		Only the minimum is stored — keeping all parallel pairs needs O(n²) memory and ran
		imports with finely tessellated elements (~5000 faces each) out of memory.
	*/
	double																m_minParallelDistance = -1;
	/*! Contains the indices of surfaces which are possible sides for this building element.*/
	std::vector<int>													m_possibleSideSurfaces;

	/*! Map store the surface indices which are connected to a space given by ID.
		Map key is id of space.
		First value is index if space surface.
		Second value is index of opening surface.
	*/
	std::map<int,std::vector<std::pair<size_t,size_t>>>					m_spaceSurfaceConnection;

	/*! Original 3D mesh from conversion IFC to carve.*/
	meshVector_t														m_originalMesh;

	/*! World position of the element's local placement origin [m] (from the IFC
		object placement chain). Fallback position for elements whose representation
		could not be converted to meshes/polygons. Valid only if m_hasPlacementPoint. */
	IBKMK::Vector3D														m_placementPoint;
	bool																m_hasPlacementPoint = false;

	/*! Original IFC entity class name (e.g. "IfcWindow", "IfcPlate") — shown as
		"IFC type" in the VICUS selection-information dialog. The BET_* enum only
		covers construction-relevant classes; everything else displayed
		"not defined" before. */
	std::string															m_ifcClassName;

	/*! Original IFC appearance color (invalid if the model carries none).*/
	QColor																m_color;

private:
	/*! Fille the surface pair vector.*/
	void findSurfacePairs(double eps);

	/*! Transforms the element geometry by using transformation matrix from productShape.
		It transforms all coordinates from local system into global system.
	*/
	void transform(std::shared_ptr<ProductShapeData> productShape);

	/*! Get the geometry from the product shape.
		It fills the surface vector m_surfaces.
	*/
	void fetchGeometry(std::shared_ptr<ProductShapeData> productShape, std::vector<ConvertError>& errors, double eps);

	/*! Find connections from this building element to openings.
		It uses the IFC connection vectors m_isUsedFromOpeningsOriginal and m_containedOpeningsOriginal.
		It fills the vectors m_usedFromOpenings and m_containedOpenings.
		Furthermore the connection ids in the opening objects will be set.
	*/
	void fetchOpenings(std::vector<Opening>& openings, double eps);

	void setThermalTransmittance();

	BuildingElementTypes												m_type;					///< Type of the building element
	bool																m_surfaceComponent;		///< If true its a construction element usable as surface
	bool																m_subSurfaceComponent;	///< If true its a opening element usable as subsurface.
	std::vector<Surface>												m_surfaces;				///< Vector of all surfaces
	/*! Vector of IFC opening object which uses this element.*/
	std::vector<std::shared_ptr<IFC4X3::IfcOpeningElement>>				m_isUsedFromOpeningsOriginal;
	/*! Vector of IFC opening objects which are contained in this building element.*/
	std::vector<std::shared_ptr<IFC4X3::IfcFeatureElementSubtraction>>	m_containedOpeningsOriginal;
	/*! Thermal transmittance (U-value) from the common property set in [W/m2K], 0 if not given.*/
	double																m_thermalTransmittance = 0;
	std::map<std::string,std::map<std::string,Property>>				m_propertyMap;

	/*! Vector of IFC opening object which uses this element.*/
	std::vector<std::shared_ptr<IFC4X3::IfcBuildingElementPart>>		m_hasElementParts;
	/*! True if the element is decomposed into other objects (\sa isDecomposed).*/
	bool																m_isDecomposed = false;
};

} // namespace IFCC

#endif // IFCC_BuildingElementH
