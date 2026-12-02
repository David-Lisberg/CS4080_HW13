#include <stdlib.h>
#include "memory.h"
#include "vm.h"
#include "table.h"
#include "chunk.h"

void* reallocate(void* pointer, size_t oldSize, size_t newSize) {
  (void)oldSize;
  if (newSize == 0) { free(pointer); return NULL; }
  void* result = realloc(pointer, newSize);
  if (result == NULL) exit(1);
  return result;
}

void retainObject(Obj* object) {
  if (object != NULL) object->referenceCount++;
}

void retainValue(Value value) {
  if (IS_OBJ(value)) retainObject(AS_OBJ(value));
}

static void unlinkObject(Obj* object) {
  Obj** link = &vm.objects;
  while (*link != NULL && *link != object) link = &(*link)->next;
  if (*link == object) *link = object->next;
}

static void freeObject(Obj* object) {
  switch (object->type) {
    case OBJ_CLOSURE: {
      ObjClosure* closure = (ObjClosure*)object;
      releaseObject((Obj*)closure->function);
      for (int i = 0; i < closure->upvalueCount; i++) releaseObject((Obj*)closure->upvalues[i]);
      FREE_ARRAY(ObjUpvalue*, closure->upvalues, closure->upvalueCount);
      FREE(ObjClosure, object);
      break;
    }
    case OBJ_FUNCTION: {
      ObjFunction* function = (ObjFunction*)object;
      releaseObject((Obj*)function->name);
      freeChunk(&function->chunk);
      FREE(ObjFunction, object);
      break;
    }
    case OBJ_NATIVE:
      FREE(ObjNative, object);
      break;
    case OBJ_STRING: {
      ObjString* string = (ObjString*)object;
      tableDelete(&vm.strings, string);
      FREE_ARRAY(char, string->chars, string->length + 1);
      FREE(ObjString, object);
      break;
    }
    case OBJ_UPVALUE: {
      ObjUpvalue* upvalue = (ObjUpvalue*)object;
      if (upvalue->location == &upvalue->closed) {
        releaseValue(upvalue->closed);
      } else {
        ObjUpvalue** link = &vm.openUpvalues;
        while (*link != NULL && *link != upvalue) link = &(*link)->next;
        if (*link == upvalue) *link = upvalue->next;
      }
      FREE(ObjUpvalue, object);
      break;
    }
  }
}

void releaseObject(Obj* object) {
  if (object == NULL) return;
  if (--object->referenceCount == 0) {
    unlinkObject(object);
    freeObject(object);
  }
}

void releaseValue(Value value) {
  if (IS_OBJ(value)) releaseObject(AS_OBJ(value));
}

void freeObjects(void) {
  Obj* object = vm.objects;
  vm.objects = NULL;
  while (object != NULL) {
    Obj* next = object->next;
    switch (object->type) {
      case OBJ_CLOSURE: {
        ObjClosure* c = (ObjClosure*)object;
        FREE_ARRAY(ObjUpvalue*, c->upvalues, c->upvalueCount);
        FREE(ObjClosure, object); break;
      }
      case OBJ_FUNCTION: {
        ObjFunction* f = (ObjFunction*)object;
        FREE_ARRAY(uint8_t, f->chunk.code, f->chunk.capacity);
        FREE_ARRAY(int, f->chunk.lines, f->chunk.capacity);
        FREE_ARRAY(Value, f->chunk.constants.values, f->chunk.constants.capacity);
        FREE(ObjFunction, object); break;
      }
      case OBJ_NATIVE: FREE(ObjNative, object); break;
      case OBJ_STRING: {
        ObjString* s = (ObjString*)object;
        FREE_ARRAY(char, s->chars, s->length + 1);
        FREE(ObjString, object); break;
      }
      case OBJ_UPVALUE: FREE(ObjUpvalue, object); break;
    }
    object = next;
  }
}
