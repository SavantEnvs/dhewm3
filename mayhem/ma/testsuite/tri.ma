//Maya ASCII 4.5 scene
requires maya "4.5";
createNode transform -n "pCube1";
	setAttr ".t" -type "double3" 1 2 3 ;
createNode mesh -n "pCubeShape1" -p "pCube1";
	setAttr -s 3 ".vt[0:2]"  0 0 0 1 0 0 0 1 0;
	setAttr -s 3 ".ed[0:2]"  0 1 0 1 2 0 2 0 0;
	setAttr -s 3 ".uvst[0].uvsp[0:2]" -type "float2" 0 0 1 0 0 1;
	setAttr -s 1 ".fc[0]" -type "polyFaces" 
		f 3 0 1 2 
		mu 0 3 0 1 2 ;
createNode file -n "file1";
	setAttr ".ftn" -type "string" "textures/a.tga";
createNode lambert -n "mat1";
connectAttr "file1.oc" "mat1.c";
