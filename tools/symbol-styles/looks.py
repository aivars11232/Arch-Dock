from depth import Look, MANY
LOOKS = {
    "porcelain": Look(upper="#ffffff", lower="#c3d0e6"),
    "colours": Look(many=MANY, upper="#ffffff", lower="#cfdcf2", shine=.45),
    "glass": Look(upper="#f4fbff", lower="#8fc4ff", clear=.45, rim=1.2, back=.7, shine=.6, shade=.35),
    "chrome": Look(upper="#ffffff", lower="#dfe7f2", metal=1.0, shade=.7, rim=1.0),
    "gold": Look(upper="#ffe9a8", lower="#e29a1b", metal=.75, shade=.6, keep=True),
    "candy": Look(upper="#ff9ad5", lower="#7a5cff", shine=.7, back=.5, keep=True),
    "ember": Look(upper="#ffd36b", lower="#ff4d2e", glow=.55, keep=True),
}

