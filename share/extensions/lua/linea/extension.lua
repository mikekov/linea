local extension = {}

function extension.context()
  return {
    document = assert(linea.document(), "no active document"),
    parameters = linea.parameters or {},
  }
end

return extension
